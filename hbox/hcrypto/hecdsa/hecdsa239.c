/***************************************************************
 * Name:      hecdsa239.c
 * Purpose:   实现hecdsa239接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa239.h"
#include "hecdsa239_curve_prime239v1.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../hconstanttime_ecc.h"

#define HECDSA239_NUM_DIGITS        ((HECDSA239_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))
#define HECDSA239_MAX_RETRY         (256)

struct hecdsa239_uint128_t
{
    uint64_t m_low;
    uint64_t m_high;
};

struct hecdsa239_point_t
{
    uint64_t x[HECDSA239_NUM_DIGITS];
    uint64_t y[HECDSA239_NUM_DIGITS];
};

#ifndef HECDSA239_RAND
#include "hdefaults.h"
#endif // HECDSA239_RAND

static int hecdsa239_get_random_number(uint64_t * vli)
{
    uint8_t bytes[HECDSA239_BYTES];
    if(hgetrandom(bytes,sizeof(bytes),0) != (hgetrandom_ssize_t)sizeof(bytes))
    {
        hsecure_zero(bytes,sizeof(bytes));
        return 0;
    }
    memset(vli,0,sizeof(uint64_t)*HECDSA239_NUM_DIGITS);
    for(size_t i=0; i < HECDSA239_BYTES; i++)
    {
        vli[i/8] |= ((uint64_t)bytes[HECDSA239_BYTES-1-i]) << ((i%8)*8);
    }
    hsecure_zero(bytes,sizeof(bytes));
    return 1;
}

static void hecdsa239_vli_clear(uint64_t * vli)
{
    size_t i;

    for(i = 0; i < HECDSA239_NUM_DIGITS; i++)
        vli[i] = 0;
}

static int hecdsa239_vli_iszero(const uint64_t * vli)
{
    uint64_t aggregate = 0;
    size_t i;

    for(i = 0; i < HECDSA239_NUM_DIGITS; i++)
    {
        aggregate |= vli[i];
    }
    return (int)hconstant_time_is_zero_u64(aggregate);
}

static uint64_t hecdsa239_vli_testbit(const uint64_t * vli, unsigned int bit)
{
    return (vli[bit / 64] & ((uint64_t)1 << (bit % 64)));
}

static unsigned int hecdsa239_vli_numdigits(const uint64_t * vli)
{
    int i;

    for(i = HECDSA239_NUM_DIGITS - 1; i >= 0 && vli[i] == 0; --i);
    return (i + 1);
}

static unsigned int hecdsa239_vli_numbits(const uint64_t * vli)
{
    uint64_t digit;
    unsigned int i;
    unsigned int n = hecdsa239_vli_numdigits(vli);

    if(n == 0)
        return 0;
    digit = vli[n - 1];
    for(i = 0; digit; i++)
        digit >>= 1;
    return ((n - 1) * 64 + i);
}

static void hecdsa239_vli_set(uint64_t * dst, const uint64_t * src)
{
    size_t i;

    for(i = 0; i < HECDSA239_NUM_DIGITS; i++)
        dst[i] = src[i];
}

static int hecdsa239_vli_cmp(const uint64_t * left,const uint64_t * right)
{
    uint64_t borrow = 0;
    uint64_t aggregate = 0;
    uint64_t word = 0;
    size_t i;

    for(i = 0; i < HECDSA239_NUM_DIGITS; i++)
    {
        aggregate |= (left[i] ^ right[i]);
        borrow = hct_sub_word(left[i], right[i], borrow, &word);
    }
    uint64_t is_equal = hconstant_time_is_zero_u64(aggregate);
    int64_t sign = (int64_t)1 - (int64_t)(borrow << 1);
    return (int)(sign * (int64_t)(is_equal ^ 1u));
}

static uint64_t hecdsa239_vli_lshift(uint64_t * result,const uint64_t * in, unsigned int shift)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA239_NUM_DIGITS; i++)
    {
        uint64_t temp = in[i];
        result[i] = (temp << shift) | carry;
        carry = temp >> (64 - shift);
    }
    return carry;
}

static void hecdsa239_vli_rshift1(uint64_t * vli)
{
    uint64_t * end = vli;
    uint64_t carry = 0;

    vli += HECDSA239_NUM_DIGITS;
    while(vli-- > end)
    {
        uint64_t temp = *vli;
        *vli = (temp >> 1) | carry;
        carry = temp << 63;
    }
}

static uint64_t hecdsa239_vli_add(uint64_t * result, const uint64_t * left,const uint64_t * right)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA239_NUM_DIGITS; i++)
    {
        carry = hct_add_word(left[i], right[i], carry, &result[i]);
    }
    return carry;
}

static uint64_t hecdsa239_vli_sub(uint64_t * result, const uint64_t * left, const uint64_t * right)
{
    uint64_t borrow = 0;
    size_t i;

    for(i = 0; i < HECDSA239_NUM_DIGITS; i++)
    {
        borrow = hct_sub_word(left[i], right[i], borrow, &result[i]);
    }
    return borrow;
}

static struct hecdsa239_uint128_t hecdsa239_mul_64_64(uint64_t left, uint64_t right)
{
    struct hecdsa239_uint128_t result;

    uint64_t a0 = left & 0xffffffffull;
    uint64_t a1 = left >> 32;
    uint64_t b0 = right & 0xffffffffull;
    uint64_t b1 = right >> 32;
    uint64_t m0 = a0 * b0;
    uint64_t m1 = a0 * b1;
    uint64_t m2 = a1 * b0;
    uint64_t m3 = a1 * b1;

    m2 += (m0 >> 32);
    m2 += m1;
    if(m2 < m1)
        m3 += 0x100000000ull;
    result.m_low = (m0 & 0xffffffffull) | (m2 << 32);
    result.m_high = m3 + (m2 >> 32);

    return result;
}

static struct hecdsa239_uint128_t hecdsa239_add_128_128(struct hecdsa239_uint128_t a, struct hecdsa239_uint128_t b)
{
    struct hecdsa239_uint128_t result;
    result.m_low = a.m_low + b.m_low;
    result.m_high = a.m_high + b.m_high + (result.m_low < a.m_low);
    return result;
}

static void hecdsa239_vli_mult(uint64_t * result,const uint64_t * left, const uint64_t * right)
{
    struct hecdsa239_uint128_t r01 = { 0, 0 };
    uint64_t r2 = 0;
    unsigned int i, k;

    for(k = 0; k < HECDSA239_NUM_DIGITS * 2 - 1; ++k)
    {
        unsigned int min = (k < HECDSA239_NUM_DIGITS ? 0 : (k + 1) - HECDSA239_NUM_DIGITS);
        for(i = min; i <= k && i < HECDSA239_NUM_DIGITS; i++)
        {
            struct hecdsa239_uint128_t product = hecdsa239_mul_64_64(left[i], right[k - i]);
            r01 = hecdsa239_add_128_128(r01, product);
            r2 += (r01.m_high < product.m_high);
        }
        result[k] = r01.m_low;
        r01.m_low = r01.m_high;
        r01.m_high = r2;
        r2 = 0;
    }
    result[HECDSA239_NUM_DIGITS * 2 - 1] = r01.m_low;
}

static void hecdsa239_vli_modadd(uint64_t * result, const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t sum[HECDSA239_NUM_DIGITS];
    uint64_t difference[HECDSA239_NUM_DIGITS];
    uint64_t carry = hct_mp_add(sum, left, right, HECDSA239_NUM_DIGITS);
    uint64_t borrow = hct_mp_sub(difference, sum, mod, HECDSA239_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64((uint64_t)((carry != 0) || (borrow == 0)));
    hct_mp_select(result, mask, difference, sum, HECDSA239_NUM_DIGITS);
    hsecure_zero(sum, sizeof(sum));
    hsecure_zero(difference, sizeof(difference));
}

static void hecdsa239_vli_modsub(uint64_t * result,const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t difference[HECDSA239_NUM_DIGITS];
    uint64_t added[HECDSA239_NUM_DIGITS];
    uint64_t borrow = hct_mp_sub(difference, left, right, HECDSA239_NUM_DIGITS);
    hct_mp_add(added, difference, mod, HECDSA239_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64(borrow);
    hct_mp_select(result, mask, added, difference, HECDSA239_NUM_DIGITS);
    hsecure_zero(difference, sizeof(difference));
    hsecure_zero(added, sizeof(added));
}

static void hecdsa239_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod);

static void hecdsa239_vli_modMult_fast(const hecdsa239_curve_t *curve,uint64_t * result,const uint64_t * left,const uint64_t * right)
{
    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    hecdsa239_vli_modmult(result,left,right,curve->p);
}

static void hecdsa239_vli_modSquare_fast(const hecdsa239_curve_t *curve,uint64_t * result,const uint64_t * left)
{
    hecdsa239_vli_modMult_fast(curve,result,left,left);
}

static void hecdsa239_vli_modinv(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
    uint64_t a[HECDSA239_NUM_DIGITS], b[HECDSA239_NUM_DIGITS], u[HECDSA239_NUM_DIGITS], v[HECDSA239_NUM_DIGITS];
    uint64_t carry;
    int cmpresult;

    if(hecdsa239_vli_iszero(input))
    {
        hecdsa239_vli_clear(result);
        return;
    }
    hecdsa239_vli_set(a, input);
    hecdsa239_vli_set(b, mod);
    hecdsa239_vli_clear(u);
    u[0] = 1;
    hecdsa239_vli_clear(v);

    while((cmpresult = hecdsa239_vli_cmp(a, b)) != 0)
    {
        carry = 0;
        if(!(a[0] & 1))
        {
            hecdsa239_vli_rshift1(a);
            if(u[0] & 1)
                carry = hecdsa239_vli_add(u, u, mod);
            hecdsa239_vli_rshift1(u);
            if(carry)
                u[HECDSA239_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(!(b[0] & 1))
        {
            hecdsa239_vli_rshift1(b);
            if(v[0] & 1)
                carry = hecdsa239_vli_add(v, v, mod);
            hecdsa239_vli_rshift1(v);
            if(carry)
                v[HECDSA239_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(cmpresult > 0)
        {
            hecdsa239_vli_sub(a, a, b);
            hecdsa239_vli_rshift1(a);
            if(hecdsa239_vli_cmp(u, v) < 0)
                hecdsa239_vli_add(u, u, mod);
            hecdsa239_vli_sub(u, u, v);
            if(u[0] & 1)
                carry = hecdsa239_vli_add(u, u, mod);
            hecdsa239_vli_rshift1(u);
            if(carry)
                u[HECDSA239_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else
        {
            hecdsa239_vli_sub(b, b, a);
            hecdsa239_vli_rshift1(b);
            if(hecdsa239_vli_cmp(v, u) < 0)
                hecdsa239_vli_add(v, v, mod);
            hecdsa239_vli_sub(v, v, u);
            if(v[0] & 1)
                carry = hecdsa239_vli_add(v, v, mod);
            hecdsa239_vli_rshift1(v);
            if(carry)
                v[HECDSA239_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
    }
    hecdsa239_vli_set(result, u);
}

static void hecdsa239_vli_modmult_secret(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modmul(result,left,right,mod,HECDSA239_NUM_DIGITS);
#else
    hecdsa239_vli_modmult(result,left,right,mod);
#endif
}

static void hecdsa239_vli_modinv_secret(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modinv(result,input,mod,HECDSA239_NUM_DIGITS);
#else
    hecdsa239_vli_modinv(result,input,mod);
#endif
}

static int hecdsa239_eccpoint_iszero(struct hecdsa239_point_t * point)
{
    return (hecdsa239_vli_iszero(point->x) && hecdsa239_vli_iszero(point->y));
}

static void hecdsa239_eccpoint_double_jacobian(const hecdsa239_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z1)
{
    uint64_t a[HECDSA239_NUM_DIGITS];
    uint64_t A[HECDSA239_NUM_DIGITS];
    uint64_t B[HECDSA239_NUM_DIGITS];
    uint64_t C[HECDSA239_NUM_DIGITS];
    uint64_t D[HECDSA239_NUM_DIGITS];
    uint64_t E[HECDSA239_NUM_DIGITS];
    uint64_t F[HECDSA239_NUM_DIGITS];
    uint64_t tmp[HECDSA239_NUM_DIGITS];
    uint64_t tmp2[HECDSA239_NUM_DIGITS];
    uint64_t X3[HECDSA239_NUM_DIGITS];
    uint64_t Y3[HECDSA239_NUM_DIGITS];
    uint64_t Z3[HECDSA239_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    if(hecdsa239_vli_iszero(z1) || hecdsa239_vli_iszero(y1))
    {
        return;
    }

    if(hecdsa239_vli_iszero(curve->a_inv))
    {
        hecdsa239_vli_clear(a);
    }
    else
    {
        hecdsa239_vli_sub(a,curve->p,curve->a_inv);
    }

    hecdsa239_vli_modSquare_fast(curve,A,x1);
    hecdsa239_vli_modSquare_fast(curve,B,y1);
    hecdsa239_vli_modSquare_fast(curve,C,B);

    hecdsa239_vli_modadd(tmp,x1,B,curve->p);
    hecdsa239_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa239_vli_modsub(tmp,tmp,A,curve->p);
    hecdsa239_vli_modsub(tmp,tmp,C,curve->p);
    hecdsa239_vli_modadd(D,tmp,tmp,curve->p);

    hecdsa239_vli_modSquare_fast(curve,tmp,z1);
    hecdsa239_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa239_vli_modMult_fast(curve,tmp,a,tmp);
    hecdsa239_vli_modadd(E,A,A,curve->p);
    hecdsa239_vli_modadd(E,E,A,curve->p);
    hecdsa239_vli_modadd(E,E,tmp,curve->p);
    hecdsa239_vli_modSquare_fast(curve,F,E);

    hecdsa239_vli_modadd(tmp,D,D,curve->p);
    hecdsa239_vli_modsub(X3,F,tmp,curve->p);

    hecdsa239_vli_modsub(tmp,D,X3,curve->p);
    hecdsa239_vli_modMult_fast(curve,tmp,E,tmp);
    hecdsa239_vli_modadd(tmp2,C,C,curve->p);
    hecdsa239_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa239_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa239_vli_modsub(Y3,tmp,tmp2,curve->p);

    hecdsa239_vli_modMult_fast(curve,tmp,y1,z1);
    hecdsa239_vli_modadd(Z3,tmp,tmp,curve->p);

    hecdsa239_vli_set(x1,X3);
    hecdsa239_vli_set(y1,Y3);
    hecdsa239_vli_set(z1,Z3);
}

static void hecdsa239_apply_z(const hecdsa239_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z)
{
    uint64_t t1[HECDSA239_NUM_DIGITS];

    hecdsa239_vli_modSquare_fast(curve,t1, z);
    hecdsa239_vli_modMult_fast(curve,x1, x1, t1);
    hecdsa239_vli_modMult_fast(curve,t1, t1, z);
    hecdsa239_vli_modMult_fast(curve,y1, y1, t1);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa239_xycz_initial_double(const hecdsa239_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2, uint64_t * initialz)
{
    uint64_t z[HECDSA239_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }

    hecdsa239_vli_set(x2, x1);
    hecdsa239_vli_set(y2, y1);
    hecdsa239_vli_clear(z);
    z[0] = 1;
    if(initialz)
        hecdsa239_vli_set(z, initialz);
    hecdsa239_apply_z(curve,x1, y1, z);
    hecdsa239_eccpoint_double_jacobian(curve,x1, y1, z);
    hecdsa239_apply_z(curve,x2, y2, z);
}
#endif


static void hecdsa239_xycz_add(const hecdsa239_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA239_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }

    hecdsa239_vli_modsub(t5, x2, x1, curve->p);
    hecdsa239_vli_modSquare_fast(curve,t5, t5);
    hecdsa239_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa239_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa239_vli_modsub(y2, y2, y1, curve->p);
    hecdsa239_vli_modSquare_fast(curve,t5, y2);
    hecdsa239_vli_modsub(t5, t5, x1, curve->p);
    hecdsa239_vli_modsub(t5, t5, x2, curve->p);
    hecdsa239_vli_modsub(x2, x2, x1, curve->p);
    hecdsa239_vli_modMult_fast(curve,y1, y1, x2);
    hecdsa239_vli_modsub(x2, x1, t5, curve->p);
    hecdsa239_vli_modMult_fast(curve,y2, y2, x2);
    hecdsa239_vli_modsub(y2, y2, y1, curve->p);
    hecdsa239_vli_set(x2, t5);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa239_xycz_addc(const hecdsa239_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA239_NUM_DIGITS];
    uint64_t t6[HECDSA239_NUM_DIGITS];
    uint64_t t7[HECDSA239_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }

    hecdsa239_vli_modsub(t5, x2, x1, curve->p);
    hecdsa239_vli_modSquare_fast(curve,t5, t5);
    hecdsa239_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa239_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa239_vli_modadd(t5, y2, y1, curve->p);
    hecdsa239_vli_modsub(y2, y2, y1, curve->p);
    hecdsa239_vli_modsub(t6, x2, x1, curve->p);
    hecdsa239_vli_modMult_fast(curve,y1, y1, t6);
    hecdsa239_vli_modadd(t6, x1, x2, curve->p);
    hecdsa239_vli_modSquare_fast(curve,x2, y2);
    hecdsa239_vli_modsub(x2, x2, t6, curve->p);
    hecdsa239_vli_modsub(t7, x1, x2, curve->p);
    hecdsa239_vli_modMult_fast(curve,y2, y2, t7);
    hecdsa239_vli_modsub(y2, y2, y1, curve->p);
    hecdsa239_vli_modSquare_fast(curve,t7, t5);
    hecdsa239_vli_modsub(t7, t7, t6, curve->p);
    hecdsa239_vli_modsub(t6, t7, x1, curve->p);
    hecdsa239_vli_modMult_fast(curve,t6, t6, t5);
    hecdsa239_vli_modsub(y1, t6, y1, curve->p);
    hecdsa239_vli_set(x1, t7);
}
#endif


static void hecdsa239_eccpoint_mult(const hecdsa239_curve_t *curve,struct hecdsa239_point_t * result, struct hecdsa239_point_t * point, uint64_t * scalar, uint64_t * initialz)
{
    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
#if HECDSA_CONSTANT_TIME
    (void)hct_ecc_scalar_mul(curve->p,curve->a_inv,HECDSA239_NUM_DIGITS,HECDSA239_BYTES*8,point->x,point->y,scalar,initialz,result->x,result->y);
#else

    if(hecdsa239_vli_iszero(scalar))
    {
        hecdsa239_vli_clear(result->x);
        hecdsa239_vli_clear(result->y);
        return;
    }
    if((hecdsa239_vli_numbits(scalar)==1) && (scalar[0]==1))
    {
        hecdsa239_vli_set(result->x,point->x);
        hecdsa239_vli_set(result->y,point->y);
        return;
    }

    uint64_t Rx[2][HECDSA239_NUM_DIGITS];
    uint64_t Ry[2][HECDSA239_NUM_DIGITS];
    uint64_t z[HECDSA239_NUM_DIGITS];
    int i, nb;

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }

    hecdsa239_vli_set(Rx[1], point->x);
    hecdsa239_vli_set(Ry[1], point->y);
    hecdsa239_xycz_initial_double(curve,Rx[1], Ry[1], Rx[0], Ry[0], initialz);
    for(i = hecdsa239_vli_numbits(scalar) - 2; i > 0; --i)
    {
        nb = !hecdsa239_vli_testbit(scalar, i);
        hecdsa239_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
        hecdsa239_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    }
    nb = !hecdsa239_vli_testbit(scalar, 0);
    hecdsa239_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
    hecdsa239_vli_modsub(z, Rx[1], Rx[0], curve->p);
    hecdsa239_vli_modMult_fast(curve,z, z, Ry[1 - nb]);
    hecdsa239_vli_modMult_fast(curve,z, z, point->x);
    hecdsa239_vli_modinv(z, z, curve->p);
    hecdsa239_vli_modMult_fast(curve,z, z, point->y);
    hecdsa239_vli_modMult_fast(curve,z, z, Rx[1 - nb]);
    hecdsa239_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    hecdsa239_apply_z(curve,Rx[0], Ry[0], z);
    hecdsa239_vli_set(result->x, Rx[0]);
    hecdsa239_vli_set(result->y, Ry[0]);

#endif
}

static void hecdsa239_ecc_bytes2native(uint64_t * native, const uint8_t * bytes)
{
    memset(native,0,sizeof(uint64_t)*HECDSA239_NUM_DIGITS);
    for(size_t i=0; i < HECDSA239_BYTES; i++)
    {
        native[i/8] |= ((uint64_t)bytes[HECDSA239_BYTES-1-i]) << ((i%8)*8);
    }
}

static void hecdsa239_ecc_native2bytes(uint8_t * bytes, const uint64_t * native)
{
    for(size_t i=0; i < HECDSA239_BYTES; i++)
    {
        bytes[HECDSA239_BYTES-1-i] = (uint8_t)(native[i/8] >> ((i%8)*8));
    }
}

static void hecdsa239_ecc_hash2native(const hecdsa239_curve_t *curve,uint64_t * native,const uint8_t * hash)
{
    unsigned int nbits;
    hecdsa239_ecc_bytes2native(native,hash);
    nbits=hecdsa239_vli_numbits(curve->n);
    if(nbits < HECDSA239_BYTES*8)
    {
        unsigned int shift=HECDSA239_BYTES*8-nbits;
        while(shift--)
        {
            hecdsa239_vli_rshift1(native);
        }
    }
}

static void hecdsa239_vli_modpow(const hecdsa239_curve_t *curve,uint64_t * result,const uint64_t * base,const uint64_t * exponent,const uint64_t * modulus)
{
    uint64_t tmp[HECDSA239_NUM_DIGITS];
    (void)modulus;
    int bits = (int)hecdsa239_vli_numbits(exponent);
    hecdsa239_vli_clear(result);
    result[0] = 1;
    for(int i = bits - 1; i >= 0; --i)
    {
        hecdsa239_vli_modSquare_fast(curve,tmp,result);
        hecdsa239_vli_set(result,tmp);
        if(hecdsa239_vli_testbit(exponent,i))
        {
            hecdsa239_vli_modMult_fast(curve,tmp,result,base);
            hecdsa239_vli_set(result,tmp);
        }
    }
}

static void hecdsa239_mod_sqrt(const hecdsa239_curve_t *curve,uint64_t * a)
{
    uint64_t p_minus_1[HECDSA239_NUM_DIGITS];
    uint64_t q[HECDSA239_NUM_DIGITS];
    uint64_t z[HECDSA239_NUM_DIGITS];
    uint64_t c[HECDSA239_NUM_DIGITS];
    uint64_t t[HECDSA239_NUM_DIGITS];
    uint64_t r[HECDSA239_NUM_DIGITS];
    uint64_t tmp[HECDSA239_NUM_DIGITS];
    uint64_t exp[HECDSA239_NUM_DIGITS];
    uint64_t one[HECDSA239_NUM_DIGITS];
    uint64_t zero[HECDSA239_NUM_DIGITS];
    uint64_t minus_one[HECDSA239_NUM_DIGITS];
    size_t s;
    size_t m;
    uint32_t base;

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    hecdsa239_vli_clear(one);
    one[0] = 1;
    hecdsa239_vli_clear(zero);
    hecdsa239_vli_sub(p_minus_1,curve->p,one);
    if((curve->p[0] & 3) == 3)
    {
        uint64_t carry = hecdsa239_vli_add(exp,curve->p,one);
        hecdsa239_vli_rshift1(exp);
        if(carry)
            exp[HECDSA239_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        hecdsa239_vli_rshift1(exp);
        hecdsa239_vli_modpow(curve,tmp,a,exp,curve->p);
        hecdsa239_vli_set(a,tmp);
        return;
    }
    s = 0;
    hecdsa239_vli_set(q,p_minus_1);
    while(!hecdsa239_vli_testbit(q,0))
    {
        hecdsa239_vli_rshift1(q);
        s++;
    }
    hecdsa239_vli_sub(minus_one,curve->p,one);
    hecdsa239_vli_set(exp,p_minus_1);
    hecdsa239_vli_rshift1(exp);
    for(base = 2; base < 0xFFFFFFFFu; base++)
    {
        hecdsa239_vli_clear(z);
        z[0] = base;
        hecdsa239_vli_modpow(curve,tmp,z,exp,curve->p);
        if(hecdsa239_vli_cmp(tmp,minus_one) == 0)
        {
            break;
        }
    }
    if(base == 0xFFFFFFFFu)
    {
        hecdsa239_vli_clear(a);
        return;
    }
    m = s;
    hecdsa239_vli_modpow(curve,c,z,q,curve->p);
    hecdsa239_vli_modpow(curve,t,a,q,curve->p);
    hecdsa239_vli_add(exp,q,one);
    hecdsa239_vli_rshift1(exp);
    hecdsa239_vli_modpow(curve,r,a,exp,curve->p);
    size_t outer_iterations = 0;
    while(hecdsa239_vli_cmp(t,one) != 0)
    {
        if(++outer_iterations > 256)
        {
            hecdsa239_vli_clear(a);
            return;
        }
        size_t i = 1;
        hecdsa239_vli_modSquare_fast(curve,tmp,t);
        while((i < m) && (hecdsa239_vli_cmp(tmp,one) != 0))
        {
            hecdsa239_vli_modSquare_fast(curve,tmp,tmp);
            i++;
        }
        if(i >= m)
        {
            hecdsa239_vli_clear(a);
            return;
        }
        hecdsa239_vli_set(exp,one);
        for(size_t j = 0; j < (m - i - 1); j++)
        {
            hecdsa239_vli_lshift(exp,exp,1);
        }
        hecdsa239_vli_modpow(curve,z,c,exp,curve->p);
        hecdsa239_vli_modSquare_fast(curve,c,z);
        hecdsa239_vli_modMult_fast(curve,tmp,t,c);
        hecdsa239_vli_set(t,tmp);
        hecdsa239_vli_modMult_fast(curve,tmp,r,z);
        hecdsa239_vli_set(r,tmp);
        m = i;
    }
    hecdsa239_vli_set(a,r);
}

static int hecdsa239_ecc_point_decompress(const hecdsa239_curve_t *curve,struct hecdsa239_point_t * point, const uint8_t * compressed)
{
    uint64_t rhs[HECDSA239_NUM_DIGITS];
    uint64_t check[HECDSA239_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    if((point==NULL) || (compressed==NULL))
    {
        return 0;
    }
    if((compressed[0]!=0x02) && (compressed[0]!=0x03))
    {
        return 0;
    }
    hecdsa239_ecc_bytes2native(point->x, compressed + 1);
    if(hecdsa239_vli_cmp(curve->p, point->x) != 1)
    {
        return 0;
    }
    hecdsa239_vli_modSquare_fast(curve,point->y, point->x);
    hecdsa239_vli_modsub(point->y, point->y, curve->a_inv, curve->p);
    hecdsa239_vli_modMult_fast(curve,point->y, point->y, point->x);
    hecdsa239_vli_modadd(point->y, point->y, curve->b, curve->p);
    memcpy(rhs,point->y,sizeof(rhs));
    hecdsa239_mod_sqrt(curve,point->y);
    hecdsa239_vli_modSquare_fast(curve,check,point->y);
    if(hecdsa239_vli_cmp(check,rhs) != 0)
    {
        return 0;
    }
    if((point->y[0] & 0x01) != (compressed[0] & 0x01))
        hecdsa239_vli_sub(point->y, curve->p, point->y);
    return 1;
}

static void hecdsa239_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
    uint64_t product[2 * HECDSA239_NUM_DIGITS];
    uint64_t modmultiple[2 * HECDSA239_NUM_DIGITS];
    unsigned int digitshift, bitshift;
    unsigned int productbits;
    unsigned int modbits = hecdsa239_vli_numbits(mod);

    hecdsa239_vli_mult(product, left, right);
    productbits = hecdsa239_vli_numbits(product + HECDSA239_NUM_DIGITS);
    if(productbits)
        productbits += HECDSA239_NUM_DIGITS * 64;
    else
        productbits = hecdsa239_vli_numbits(product);
    if(productbits < modbits)
    {
        hecdsa239_vli_set(result, product);
        return;
    }
    hecdsa239_vli_clear(modmultiple);
    hecdsa239_vli_clear(modmultiple + HECDSA239_NUM_DIGITS);
    digitshift = (productbits - modbits) / 64;
    bitshift = (productbits - modbits) % 64;
    if(bitshift)
        modmultiple[digitshift + HECDSA239_NUM_DIGITS] = hecdsa239_vli_lshift(modmultiple + digitshift, mod, bitshift);
    else
        hecdsa239_vli_set(modmultiple + digitshift, mod);
    hecdsa239_vli_clear(result);
    result[0] = 1;
    while(productbits > HECDSA239_NUM_DIGITS * 64 || hecdsa239_vli_cmp(modmultiple, mod) >= 0)
    {
        int l_cmp = hecdsa239_vli_cmp(modmultiple + HECDSA239_NUM_DIGITS, product + HECDSA239_NUM_DIGITS);
        if(l_cmp < 0 || (l_cmp == 0 && hecdsa239_vli_cmp(modmultiple, product) <= 0))
        {
            if(hecdsa239_vli_sub(product, product, modmultiple))
                hecdsa239_vli_sub(product + HECDSA239_NUM_DIGITS, product + HECDSA239_NUM_DIGITS, result);
            hecdsa239_vli_sub(product + HECDSA239_NUM_DIGITS, product + HECDSA239_NUM_DIGITS, modmultiple + HECDSA239_NUM_DIGITS);
        }
        uint64_t carry = (modmultiple[HECDSA239_NUM_DIGITS] & 0x01) << 63;
        hecdsa239_vli_rshift1(modmultiple + HECDSA239_NUM_DIGITS);
        hecdsa239_vli_rshift1(modmultiple);
        modmultiple[HECDSA239_NUM_DIGITS - 1] |= carry;
        --productbits;
    }
    hecdsa239_vli_set(result, product);
}

static unsigned int hecdsa239_umax(unsigned int a, unsigned int b)
{
    return (a > b ? a : b);
}

int hecdsa239_ecdh256_keygen(const hecdsa239_curve_t *curve,const hecdsa239_public_key_t public_key, const hecdsa239_private_key_t private_key, hecdsa239_shared_key_t shared_key)
{
    struct hecdsa239_point_t lpublic;
    struct hecdsa239_point_t product;
    uint64_t lprivate[HECDSA239_NUM_DIGITS];
    uint64_t lrandom[HECDSA239_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    if(!hecdsa239_get_random_number(lrandom))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA239_SHARED_KEY_SIZE);
        return 0;
    }
    if(!hecdsa239_ecc_point_decompress(curve,&lpublic, public_key))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA239_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa239_ecc_bytes2native(lprivate, private_key);
    if(hecdsa239_vli_iszero(lprivate) || (hecdsa239_vli_cmp(curve->n, lprivate) != 1))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA239_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa239_eccpoint_mult(curve,&product, &lpublic, lprivate, lrandom);
    hecdsa239_ecc_native2bytes(shared_key, product.x);
    bool ok=!hecdsa239_eccpoint_iszero(&product);
    if(!ok)
    {
        hsecure_zero(shared_key,HECDSA239_SHARED_KEY_SIZE);
    }
    hsecure_zero(lrandom,sizeof(lrandom));
    hsecure_zero(lprivate,sizeof(lprivate));
    return ok;
}


int hecdsa239_public_key_from_private(const hecdsa239_curve_t *curve,hecdsa239_public_key_t public_key,const hecdsa239_private_key_t private_key)
{
    uint64_t lprivate[HECDSA239_NUM_DIGITS];
    struct hecdsa239_point_t lpublic;
    struct hecdsa239_point_t curve_g;

    if((public_key == NULL) || (private_key == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    hecdsa239_ecc_bytes2native(lprivate,private_key);
    if(hecdsa239_vli_iszero(lprivate) || (hecdsa239_vli_cmp(curve->n,lprivate) != 1))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));
    hecdsa239_eccpoint_mult(curve,&lpublic,&curve_g,lprivate,NULL);
    if(hecdsa239_eccpoint_iszero(&lpublic))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    hecdsa239_ecc_native2bytes(public_key + 1,lpublic.x);
    public_key[0] = 2 + (lpublic.y[0] & 0x01);
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa239_keygen(const hecdsa239_curve_t *curve,hecdsa239_public_key_t public_key, hecdsa239_private_key_t private_key)
{
    uint64_t lprivate[HECDSA239_NUM_DIGITS];
    int retry = 0;

    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    do
    {
        if(!hecdsa239_get_random_number(lprivate) || (retry++ >= HECDSA239_MAX_RETRY))
        {
            hsecure_zero(lprivate,sizeof(lprivate));
            hsecure_zero(private_key,HECDSA239_PRIVATE_KEY_SIZE);
            hsecure_zero(public_key,HECDSA239_PUBLIC_KEY_SIZE);
            return 0;
        }
        hecdsa239_ecc_native2bytes(private_key,lprivate);
    }
    while(!hecdsa239_public_key_from_private(curve,public_key,private_key));
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa239_public_key_decompress(const hecdsa239_curve_t *curve,const hecdsa239_public_key_t public_key,hecdsa239_public_decompress_key_t public_key_decompress)
{
    struct hecdsa239_point_t lpublic;
    if(public_key_decompress==NULL)
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    if(!hecdsa239_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa239_ecc_native2bytes(public_key_decompress, lpublic.x);
    hecdsa239_ecc_native2bytes(public_key_decompress+HECDSA239_BYTES, lpublic.y);

    return 1;
}

int hecdsa239_sign(const hecdsa239_curve_t *curve,const hecdsa239_private_key_t private_key, const hecdsa239_hash_t hash256, hecdsa239_signature_t signature)
{
    uint64_t k[HECDSA239_NUM_DIGITS];
    uint64_t tmp[HECDSA239_NUM_DIGITS];
    uint64_t s[HECDSA239_NUM_DIGITS];
    struct hecdsa239_point_t p;
    int retry = 0;
    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    struct hecdsa239_point_t curve_g;
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));

    hecdsa239_ecc_bytes2native(tmp, private_key);
    if(hecdsa239_vli_iszero(tmp) || (hecdsa239_vli_cmp(curve->n, tmp) != 1))
    {
        hsecure_zero(signature,HECDSA239_SIGNATURE_SIZE);
        hsecure_zero(tmp,sizeof(tmp));
        return 0;
    }

    for(;;)
    {
        if(!hecdsa239_get_random_number(k) || (retry++ >= HECDSA239_MAX_RETRY))
        {
            hsecure_zero(k,sizeof(k));
            hsecure_zero(signature,HECDSA239_SIGNATURE_SIZE);
            return 0;
        }
        if(hecdsa239_vli_iszero(k) || (hecdsa239_vli_cmp(curve->n, k) != 1))
        {
            continue;
        }
        hecdsa239_eccpoint_mult(curve,&p, &curve_g, k, NULL);
        while(hecdsa239_vli_cmp(curve->n, p.x) != 1)
            hecdsa239_vli_sub(p.x, p.x, curve->n);
        if(hecdsa239_vli_iszero(p.x))
        {
            continue;
        }
        hecdsa239_ecc_bytes2native(tmp, private_key);
        hecdsa239_vli_modmult_secret(s, p.x, tmp, curve->n);
        hecdsa239_ecc_hash2native(curve,tmp,hash256);
        hecdsa239_vli_modadd(s, tmp, s, curve->n);
        hecdsa239_vli_modinv_secret(k, k, curve->n);
        hecdsa239_vli_modmult_secret(s, s, k, curve->n);
        if(hecdsa239_vli_iszero(s))
        {
            continue;
        }
        break;
    }
    hecdsa239_ecc_native2bytes(signature, p.x);
    hecdsa239_ecc_native2bytes(signature + HECDSA239_BYTES, s);
    hsecure_zero(k,sizeof(k));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(&p,sizeof(p));

    return 1;
}

int hecdsa239_verify(const hecdsa239_curve_t *curve,const hecdsa239_public_key_t public_key, const hecdsa239_hash_t hash256, const hecdsa239_signature_t signature)
{
    uint64_t u1[HECDSA239_NUM_DIGITS], u2[HECDSA239_NUM_DIGITS];
    uint64_t z[HECDSA239_NUM_DIGITS];
    struct hecdsa239_point_t lpublic, sum;
    uint64_t rx[HECDSA239_NUM_DIGITS];
    uint64_t ry[HECDSA239_NUM_DIGITS];
    uint64_t tx[HECDSA239_NUM_DIGITS];
    uint64_t ty[HECDSA239_NUM_DIGITS];
    uint64_t tz[HECDSA239_NUM_DIGITS];
    uint64_t r[HECDSA239_NUM_DIGITS], s[HECDSA239_NUM_DIGITS];
    int i;
    if(curve==NULL)
    {
        curve=&hecdsa239_curve_prime239v1;
    }
    struct hecdsa239_point_t curve_g;
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));



    if(!hecdsa239_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa239_ecc_bytes2native(r, signature);
    hecdsa239_ecc_bytes2native(s, signature + HECDSA239_BYTES);
    if(hecdsa239_vli_iszero(r) || hecdsa239_vli_iszero(s))
        return 0;
    if(hecdsa239_vli_cmp(curve->n, r) != 1 || hecdsa239_vli_cmp(curve->n, s) != 1)
        return 0;
    hecdsa239_vli_modinv(z, s, curve->n);
    hecdsa239_ecc_hash2native(curve,u1,hash256);
    hecdsa239_vli_modmult(u1, u1, z, curve->n);
    hecdsa239_vli_modmult(u2, r, z, curve->n);
    hecdsa239_vli_set(sum.x, lpublic.x);
    hecdsa239_vli_set(sum.y, lpublic.y);
    hecdsa239_vli_set(tx, curve_g.x);
    hecdsa239_vli_set(ty, curve_g.y);
    hecdsa239_vli_modsub(z, sum.x, tx, curve->p);
    hecdsa239_xycz_add(curve,tx, ty, sum.x, sum.y);
    hecdsa239_vli_modinv(z, z, curve->p);
    hecdsa239_apply_z(curve,sum.x, sum.y, z);
    struct hecdsa239_point_t * points[4] = { NULL, &curve_g, &lpublic, &sum };
    unsigned int numbits = hecdsa239_umax(hecdsa239_vli_numbits(u1), hecdsa239_vli_numbits(u2));
    struct hecdsa239_point_t * point = points[(!!hecdsa239_vli_testbit(u1, numbits - 1)) | ((!!hecdsa239_vli_testbit(u2, numbits - 1)) << 1)];
    hecdsa239_vli_set(rx, point->x);
    hecdsa239_vli_set(ry, point->y);
    hecdsa239_vli_clear(z);
    z[0] = 1;
    for(i = numbits - 2; i >= 0; --i)
    {
        hecdsa239_eccpoint_double_jacobian(curve,rx, ry, z);
        int index = (!!hecdsa239_vli_testbit(u1, i)) | ((!!hecdsa239_vli_testbit(u2, i)) << 1);
        struct hecdsa239_point_t * point = points[index];
        if(point)
        {
            hecdsa239_vli_set(tx, point->x);
            hecdsa239_vli_set(ty, point->y);
            hecdsa239_apply_z(curve,tx, ty, z);
            hecdsa239_vli_modsub(tz, rx, tx, curve->p);
            hecdsa239_xycz_add(curve,tx, ty, rx, ry);
            hecdsa239_vli_modMult_fast(curve,z, z, tz);
        }
    }
    hecdsa239_vli_modinv(z, z, curve->p);
    hecdsa239_apply_z(curve,rx, ry, z);
    while(hecdsa239_vli_cmp(curve->n, rx) != 1)
        hecdsa239_vli_sub(rx, rx, curve->n);
    return (hecdsa239_vli_cmp(rx, r) == 0);
}
