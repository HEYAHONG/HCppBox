/***************************************************************
 * Name:      hecdsa112.c
 * Purpose:   实现hecdsa112接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa112.h"
#include "hecdsa112_curve_secp112r1.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../hconstanttime_ecc.h"

#define HECDSA112_NUM_DIGITS        ((HECDSA112_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))
#define HECDSA112_MAX_RETRY         (256)

struct hecdsa112_uint128_t
{
    uint64_t m_low;
    uint64_t m_high;
};

struct hecdsa112_point_t
{
    uint64_t x[HECDSA112_NUM_DIGITS];
    uint64_t y[HECDSA112_NUM_DIGITS];
};

#ifndef HECDSA112_RAND
#include "hdefaults.h"
#endif // HECDSA112_RAND

static int hecdsa112_get_random_number(uint64_t * vli)
{
    uint8_t bytes[HECDSA112_BYTES];
    if(hgetrandom(bytes,sizeof(bytes),0) != (hgetrandom_ssize_t)sizeof(bytes))
    {
        hsecure_zero(bytes,sizeof(bytes));
        return 0;
    }
    memset(vli,0,sizeof(uint64_t)*HECDSA112_NUM_DIGITS);
    for(size_t i=0; i < HECDSA112_BYTES; i++)
    {
        vli[i/8] |= ((uint64_t)bytes[HECDSA112_BYTES-1-i]) << ((i%8)*8);
    }
    hsecure_zero(bytes,sizeof(bytes));
    return 1;
}

static void hecdsa112_vli_clear(uint64_t * vli)
{
    size_t i;

    for(i = 0; i < HECDSA112_NUM_DIGITS; i++)
        vli[i] = 0;
}

static int hecdsa112_vli_iszero(const uint64_t * vli)
{
    uint64_t aggregate = 0;
    size_t i;

    for(i = 0; i < HECDSA112_NUM_DIGITS; i++)
    {
        aggregate |= vli[i];
    }
    return (int)hconstant_time_is_zero_u64(aggregate);
}

static uint64_t hecdsa112_vli_testbit(const uint64_t * vli, unsigned int bit)
{
    return (vli[bit / 64] & ((uint64_t)1 << (bit % 64)));
}

static unsigned int hecdsa112_vli_numdigits(const uint64_t * vli)
{
    int i;

    for(i = HECDSA112_NUM_DIGITS - 1; i >= 0 && vli[i] == 0; --i);
    return (i + 1);
}

static unsigned int hecdsa112_vli_numbits(const uint64_t * vli)
{
    uint64_t digit;
    unsigned int i;
    unsigned int n = hecdsa112_vli_numdigits(vli);

    if(n == 0)
        return 0;
    digit = vli[n - 1];
    for(i = 0; digit; i++)
        digit >>= 1;
    return ((n - 1) * 64 + i);
}

static void hecdsa112_vli_set(uint64_t * dst, const uint64_t * src)
{
    size_t i;

    for(i = 0; i < HECDSA112_NUM_DIGITS; i++)
        dst[i] = src[i];
}

static int hecdsa112_vli_cmp(const uint64_t * left,const uint64_t * right)
{
    uint64_t borrow = 0;
    uint64_t aggregate = 0;
    uint64_t word = 0;
    size_t i;

    for(i = 0; i < HECDSA112_NUM_DIGITS; i++)
    {
        aggregate |= (left[i] ^ right[i]);
        borrow = hct_sub_word(left[i], right[i], borrow, &word);
    }
    uint64_t is_equal = hconstant_time_is_zero_u64(aggregate);
    int64_t sign = (int64_t)1 - (int64_t)(borrow << 1);
    return (int)(sign * (int64_t)(is_equal ^ 1u));
}

static uint64_t hecdsa112_vli_lshift(uint64_t * result,const uint64_t * in, unsigned int shift)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA112_NUM_DIGITS; i++)
    {
        uint64_t temp = in[i];
        result[i] = (temp << shift) | carry;
        carry = temp >> (64 - shift);
    }
    return carry;
}

static void hecdsa112_vli_rshift1(uint64_t * vli)
{
    uint64_t * end = vli;
    uint64_t carry = 0;

    vli += HECDSA112_NUM_DIGITS;
    while(vli-- > end)
    {
        uint64_t temp = *vli;
        *vli = (temp >> 1) | carry;
        carry = temp << 63;
    }
}

static uint64_t hecdsa112_vli_add(uint64_t * result, const uint64_t * left,const uint64_t * right)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA112_NUM_DIGITS; i++)
    {
        carry = hct_add_word(left[i], right[i], carry, &result[i]);
    }
    return carry;
}

static uint64_t hecdsa112_vli_sub(uint64_t * result, const uint64_t * left, const uint64_t * right)
{
    uint64_t borrow = 0;
    size_t i;

    for(i = 0; i < HECDSA112_NUM_DIGITS; i++)
    {
        borrow = hct_sub_word(left[i], right[i], borrow, &result[i]);
    }
    return borrow;
}

static struct hecdsa112_uint128_t hecdsa112_mul_64_64(uint64_t left, uint64_t right)
{
    struct hecdsa112_uint128_t result;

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

static struct hecdsa112_uint128_t hecdsa112_add_128_128(struct hecdsa112_uint128_t a, struct hecdsa112_uint128_t b)
{
    struct hecdsa112_uint128_t result;
    result.m_low = a.m_low + b.m_low;
    result.m_high = a.m_high + b.m_high + (result.m_low < a.m_low);
    return result;
}

static void hecdsa112_vli_mult(uint64_t * result,const uint64_t * left, const uint64_t * right)
{
    struct hecdsa112_uint128_t r01 = { 0, 0 };
    uint64_t r2 = 0;
    unsigned int i, k;

    for(k = 0; k < HECDSA112_NUM_DIGITS * 2 - 1; ++k)
    {
        unsigned int min = (k < HECDSA112_NUM_DIGITS ? 0 : (k + 1) - HECDSA112_NUM_DIGITS);
        for(i = min; i <= k && i < HECDSA112_NUM_DIGITS; i++)
        {
            struct hecdsa112_uint128_t product = hecdsa112_mul_64_64(left[i], right[k - i]);
            r01 = hecdsa112_add_128_128(r01, product);
            r2 += (r01.m_high < product.m_high);
        }
        result[k] = r01.m_low;
        r01.m_low = r01.m_high;
        r01.m_high = r2;
        r2 = 0;
    }
    result[HECDSA112_NUM_DIGITS * 2 - 1] = r01.m_low;
}

static void hecdsa112_vli_modadd(uint64_t * result, const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t sum[HECDSA112_NUM_DIGITS];
    uint64_t difference[HECDSA112_NUM_DIGITS];
    uint64_t carry = hct_mp_add(sum, left, right, HECDSA112_NUM_DIGITS);
    uint64_t borrow = hct_mp_sub(difference, sum, mod, HECDSA112_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64((uint64_t)((carry != 0) || (borrow == 0)));
    hct_mp_select(result, mask, difference, sum, HECDSA112_NUM_DIGITS);
    hsecure_zero(sum, sizeof(sum));
    hsecure_zero(difference, sizeof(difference));
}

static void hecdsa112_vli_modsub(uint64_t * result,const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t difference[HECDSA112_NUM_DIGITS];
    uint64_t added[HECDSA112_NUM_DIGITS];
    uint64_t borrow = hct_mp_sub(difference, left, right, HECDSA112_NUM_DIGITS);
    hct_mp_add(added, difference, mod, HECDSA112_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64(borrow);
    hct_mp_select(result, mask, added, difference, HECDSA112_NUM_DIGITS);
    hsecure_zero(difference, sizeof(difference));
    hsecure_zero(added, sizeof(added));
}

static void hecdsa112_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod);

static void hecdsa112_vli_modMult_fast(const hecdsa112_curve_t *curve,uint64_t * result,const uint64_t * left,const uint64_t * right)
{
    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    hecdsa112_vli_modmult(result,left,right,curve->p);
}

static void hecdsa112_vli_modSquare_fast(const hecdsa112_curve_t *curve,uint64_t * result,const uint64_t * left)
{
    hecdsa112_vli_modMult_fast(curve,result,left,left);
}

static void hecdsa112_vli_modinv(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
    uint64_t a[HECDSA112_NUM_DIGITS], b[HECDSA112_NUM_DIGITS], u[HECDSA112_NUM_DIGITS], v[HECDSA112_NUM_DIGITS];
    uint64_t carry;
    int cmpresult;

    if(hecdsa112_vli_iszero(input))
    {
        hecdsa112_vli_clear(result);
        return;
    }
    hecdsa112_vli_set(a, input);
    hecdsa112_vli_set(b, mod);
    hecdsa112_vli_clear(u);
    u[0] = 1;
    hecdsa112_vli_clear(v);

    while((cmpresult = hecdsa112_vli_cmp(a, b)) != 0)
    {
        carry = 0;
        if(!(a[0] & 1))
        {
            hecdsa112_vli_rshift1(a);
            if(u[0] & 1)
                carry = hecdsa112_vli_add(u, u, mod);
            hecdsa112_vli_rshift1(u);
            if(carry)
                u[HECDSA112_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(!(b[0] & 1))
        {
            hecdsa112_vli_rshift1(b);
            if(v[0] & 1)
                carry = hecdsa112_vli_add(v, v, mod);
            hecdsa112_vli_rshift1(v);
            if(carry)
                v[HECDSA112_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(cmpresult > 0)
        {
            hecdsa112_vli_sub(a, a, b);
            hecdsa112_vli_rshift1(a);
            if(hecdsa112_vli_cmp(u, v) < 0)
                hecdsa112_vli_add(u, u, mod);
            hecdsa112_vli_sub(u, u, v);
            if(u[0] & 1)
                carry = hecdsa112_vli_add(u, u, mod);
            hecdsa112_vli_rshift1(u);
            if(carry)
                u[HECDSA112_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else
        {
            hecdsa112_vli_sub(b, b, a);
            hecdsa112_vli_rshift1(b);
            if(hecdsa112_vli_cmp(v, u) < 0)
                hecdsa112_vli_add(v, v, mod);
            hecdsa112_vli_sub(v, v, u);
            if(v[0] & 1)
                carry = hecdsa112_vli_add(v, v, mod);
            hecdsa112_vli_rshift1(v);
            if(carry)
                v[HECDSA112_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
    }
    hecdsa112_vli_set(result, u);
}

static void hecdsa112_vli_modmult_secret(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modmul(result,left,right,mod,HECDSA112_NUM_DIGITS);
#else
    hecdsa112_vli_modmult(result,left,right,mod);
#endif
}

static void hecdsa112_vli_modinv_secret(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modinv(result,input,mod,HECDSA112_NUM_DIGITS);
#else
    hecdsa112_vli_modinv(result,input,mod);
#endif
}

static int hecdsa112_eccpoint_iszero(struct hecdsa112_point_t * point)
{
    return (hecdsa112_vli_iszero(point->x) && hecdsa112_vli_iszero(point->y));
}

static void hecdsa112_eccpoint_double_jacobian(const hecdsa112_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z1)
{
    uint64_t a[HECDSA112_NUM_DIGITS];
    uint64_t A[HECDSA112_NUM_DIGITS];
    uint64_t B[HECDSA112_NUM_DIGITS];
    uint64_t C[HECDSA112_NUM_DIGITS];
    uint64_t D[HECDSA112_NUM_DIGITS];
    uint64_t E[HECDSA112_NUM_DIGITS];
    uint64_t F[HECDSA112_NUM_DIGITS];
    uint64_t tmp[HECDSA112_NUM_DIGITS];
    uint64_t tmp2[HECDSA112_NUM_DIGITS];
    uint64_t X3[HECDSA112_NUM_DIGITS];
    uint64_t Y3[HECDSA112_NUM_DIGITS];
    uint64_t Z3[HECDSA112_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    if(hecdsa112_vli_iszero(z1) || hecdsa112_vli_iszero(y1))
    {
        return;
    }

    if(hecdsa112_vli_iszero(curve->a_inv))
    {
        hecdsa112_vli_clear(a);
    }
    else
    {
        hecdsa112_vli_sub(a,curve->p,curve->a_inv);
    }

    hecdsa112_vli_modSquare_fast(curve,A,x1);
    hecdsa112_vli_modSquare_fast(curve,B,y1);
    hecdsa112_vli_modSquare_fast(curve,C,B);

    hecdsa112_vli_modadd(tmp,x1,B,curve->p);
    hecdsa112_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa112_vli_modsub(tmp,tmp,A,curve->p);
    hecdsa112_vli_modsub(tmp,tmp,C,curve->p);
    hecdsa112_vli_modadd(D,tmp,tmp,curve->p);

    hecdsa112_vli_modSquare_fast(curve,tmp,z1);
    hecdsa112_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa112_vli_modMult_fast(curve,tmp,a,tmp);
    hecdsa112_vli_modadd(E,A,A,curve->p);
    hecdsa112_vli_modadd(E,E,A,curve->p);
    hecdsa112_vli_modadd(E,E,tmp,curve->p);
    hecdsa112_vli_modSquare_fast(curve,F,E);

    hecdsa112_vli_modadd(tmp,D,D,curve->p);
    hecdsa112_vli_modsub(X3,F,tmp,curve->p);

    hecdsa112_vli_modsub(tmp,D,X3,curve->p);
    hecdsa112_vli_modMult_fast(curve,tmp,E,tmp);
    hecdsa112_vli_modadd(tmp2,C,C,curve->p);
    hecdsa112_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa112_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa112_vli_modsub(Y3,tmp,tmp2,curve->p);

    hecdsa112_vli_modMult_fast(curve,tmp,y1,z1);
    hecdsa112_vli_modadd(Z3,tmp,tmp,curve->p);

    hecdsa112_vli_set(x1,X3);
    hecdsa112_vli_set(y1,Y3);
    hecdsa112_vli_set(z1,Z3);
}

static void hecdsa112_apply_z(const hecdsa112_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z)
{
    uint64_t t1[HECDSA112_NUM_DIGITS];

    hecdsa112_vli_modSquare_fast(curve,t1, z);
    hecdsa112_vli_modMult_fast(curve,x1, x1, t1);
    hecdsa112_vli_modMult_fast(curve,t1, t1, z);
    hecdsa112_vli_modMult_fast(curve,y1, y1, t1);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa112_xycz_initial_double(const hecdsa112_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2, uint64_t * initialz)
{
    uint64_t z[HECDSA112_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }

    hecdsa112_vli_set(x2, x1);
    hecdsa112_vli_set(y2, y1);
    hecdsa112_vli_clear(z);
    z[0] = 1;
    if(initialz)
        hecdsa112_vli_set(z, initialz);
    hecdsa112_apply_z(curve,x1, y1, z);
    hecdsa112_eccpoint_double_jacobian(curve,x1, y1, z);
    hecdsa112_apply_z(curve,x2, y2, z);
}
#endif


static void hecdsa112_xycz_add(const hecdsa112_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA112_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }

    hecdsa112_vli_modsub(t5, x2, x1, curve->p);
    hecdsa112_vli_modSquare_fast(curve,t5, t5);
    hecdsa112_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa112_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa112_vli_modsub(y2, y2, y1, curve->p);
    hecdsa112_vli_modSquare_fast(curve,t5, y2);
    hecdsa112_vli_modsub(t5, t5, x1, curve->p);
    hecdsa112_vli_modsub(t5, t5, x2, curve->p);
    hecdsa112_vli_modsub(x2, x2, x1, curve->p);
    hecdsa112_vli_modMult_fast(curve,y1, y1, x2);
    hecdsa112_vli_modsub(x2, x1, t5, curve->p);
    hecdsa112_vli_modMult_fast(curve,y2, y2, x2);
    hecdsa112_vli_modsub(y2, y2, y1, curve->p);
    hecdsa112_vli_set(x2, t5);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa112_xycz_addc(const hecdsa112_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA112_NUM_DIGITS];
    uint64_t t6[HECDSA112_NUM_DIGITS];
    uint64_t t7[HECDSA112_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }

    hecdsa112_vli_modsub(t5, x2, x1, curve->p);
    hecdsa112_vli_modSquare_fast(curve,t5, t5);
    hecdsa112_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa112_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa112_vli_modadd(t5, y2, y1, curve->p);
    hecdsa112_vli_modsub(y2, y2, y1, curve->p);
    hecdsa112_vli_modsub(t6, x2, x1, curve->p);
    hecdsa112_vli_modMult_fast(curve,y1, y1, t6);
    hecdsa112_vli_modadd(t6, x1, x2, curve->p);
    hecdsa112_vli_modSquare_fast(curve,x2, y2);
    hecdsa112_vli_modsub(x2, x2, t6, curve->p);
    hecdsa112_vli_modsub(t7, x1, x2, curve->p);
    hecdsa112_vli_modMult_fast(curve,y2, y2, t7);
    hecdsa112_vli_modsub(y2, y2, y1, curve->p);
    hecdsa112_vli_modSquare_fast(curve,t7, t5);
    hecdsa112_vli_modsub(t7, t7, t6, curve->p);
    hecdsa112_vli_modsub(t6, t7, x1, curve->p);
    hecdsa112_vli_modMult_fast(curve,t6, t6, t5);
    hecdsa112_vli_modsub(y1, t6, y1, curve->p);
    hecdsa112_vli_set(x1, t7);
}
#endif


static void hecdsa112_eccpoint_mult(const hecdsa112_curve_t *curve,struct hecdsa112_point_t * result, struct hecdsa112_point_t * point, uint64_t * scalar, uint64_t * initialz)
{
    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
#if HECDSA_CONSTANT_TIME
    (void)hct_ecc_scalar_mul(curve->p,curve->a_inv,HECDSA112_NUM_DIGITS,HECDSA112_BYTES*8,point->x,point->y,scalar,initialz,result->x,result->y);
#else

    if(hecdsa112_vli_iszero(scalar))
    {
        hecdsa112_vli_clear(result->x);
        hecdsa112_vli_clear(result->y);
        return;
    }
    if((hecdsa112_vli_numbits(scalar)==1) && (scalar[0]==1))
    {
        hecdsa112_vli_set(result->x,point->x);
        hecdsa112_vli_set(result->y,point->y);
        return;
    }

    uint64_t Rx[2][HECDSA112_NUM_DIGITS];
    uint64_t Ry[2][HECDSA112_NUM_DIGITS];
    uint64_t z[HECDSA112_NUM_DIGITS];
    int i, nb;

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }

    hecdsa112_vli_set(Rx[1], point->x);
    hecdsa112_vli_set(Ry[1], point->y);
    hecdsa112_xycz_initial_double(curve,Rx[1], Ry[1], Rx[0], Ry[0], initialz);
    for(i = hecdsa112_vli_numbits(scalar) - 2; i > 0; --i)
    {
        nb = !hecdsa112_vli_testbit(scalar, i);
        hecdsa112_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
        hecdsa112_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    }
    nb = !hecdsa112_vli_testbit(scalar, 0);
    hecdsa112_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
    hecdsa112_vli_modsub(z, Rx[1], Rx[0], curve->p);
    hecdsa112_vli_modMult_fast(curve,z, z, Ry[1 - nb]);
    hecdsa112_vli_modMult_fast(curve,z, z, point->x);
    hecdsa112_vli_modinv(z, z, curve->p);
    hecdsa112_vli_modMult_fast(curve,z, z, point->y);
    hecdsa112_vli_modMult_fast(curve,z, z, Rx[1 - nb]);
    hecdsa112_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    hecdsa112_apply_z(curve,Rx[0], Ry[0], z);
    hecdsa112_vli_set(result->x, Rx[0]);
    hecdsa112_vli_set(result->y, Ry[0]);

#endif
}

static void hecdsa112_ecc_bytes2native(uint64_t * native, const uint8_t * bytes)
{
    memset(native,0,sizeof(uint64_t)*HECDSA112_NUM_DIGITS);
    for(size_t i=0; i < HECDSA112_BYTES; i++)
    {
        native[i/8] |= ((uint64_t)bytes[HECDSA112_BYTES-1-i]) << ((i%8)*8);
    }
}

static void hecdsa112_ecc_native2bytes(uint8_t * bytes, const uint64_t * native)
{
    for(size_t i=0; i < HECDSA112_BYTES; i++)
    {
        bytes[HECDSA112_BYTES-1-i] = (uint8_t)(native[i/8] >> ((i%8)*8));
    }
}

static void hecdsa112_ecc_hash2native(const hecdsa112_curve_t *curve,uint64_t * native,const uint8_t * hash)
{
    unsigned int nbits;
    hecdsa112_ecc_bytes2native(native,hash);
    nbits=hecdsa112_vli_numbits(curve->n);
    if(nbits < HECDSA112_BYTES*8)
    {
        unsigned int shift=HECDSA112_BYTES*8-nbits;
        while(shift--)
        {
            hecdsa112_vli_rshift1(native);
        }
    }
}

static void hecdsa112_vli_modpow(const hecdsa112_curve_t *curve,uint64_t * result,const uint64_t * base,const uint64_t * exponent,const uint64_t * modulus)
{
    uint64_t tmp[HECDSA112_NUM_DIGITS];
    (void)modulus;
    int bits = (int)hecdsa112_vli_numbits(exponent);
    hecdsa112_vli_clear(result);
    result[0] = 1;
    for(int i = bits - 1; i >= 0; --i)
    {
        hecdsa112_vli_modSquare_fast(curve,tmp,result);
        hecdsa112_vli_set(result,tmp);
        if(hecdsa112_vli_testbit(exponent,i))
        {
            hecdsa112_vli_modMult_fast(curve,tmp,result,base);
            hecdsa112_vli_set(result,tmp);
        }
    }
}

static void hecdsa112_mod_sqrt(const hecdsa112_curve_t *curve,uint64_t * a)
{
    uint64_t p_minus_1[HECDSA112_NUM_DIGITS];
    uint64_t q[HECDSA112_NUM_DIGITS];
    uint64_t z[HECDSA112_NUM_DIGITS];
    uint64_t c[HECDSA112_NUM_DIGITS];
    uint64_t t[HECDSA112_NUM_DIGITS];
    uint64_t r[HECDSA112_NUM_DIGITS];
    uint64_t tmp[HECDSA112_NUM_DIGITS];
    uint64_t exp[HECDSA112_NUM_DIGITS];
    uint64_t one[HECDSA112_NUM_DIGITS];
    uint64_t zero[HECDSA112_NUM_DIGITS];
    uint64_t minus_one[HECDSA112_NUM_DIGITS];
    size_t s;
    size_t m;
    uint32_t base;

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    hecdsa112_vli_clear(one);
    one[0] = 1;
    hecdsa112_vli_clear(zero);
    hecdsa112_vli_sub(p_minus_1,curve->p,one);
    if((curve->p[0] & 3) == 3)
    {
        uint64_t carry = hecdsa112_vli_add(exp,curve->p,one);
        hecdsa112_vli_rshift1(exp);
        if(carry)
            exp[HECDSA112_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        hecdsa112_vli_rshift1(exp);
        hecdsa112_vli_modpow(curve,tmp,a,exp,curve->p);
        hecdsa112_vli_set(a,tmp);
        return;
    }
    s = 0;
    hecdsa112_vli_set(q,p_minus_1);
    while(!hecdsa112_vli_testbit(q,0))
    {
        hecdsa112_vli_rshift1(q);
        s++;
    }
    hecdsa112_vli_sub(minus_one,curve->p,one);
    hecdsa112_vli_set(exp,p_minus_1);
    hecdsa112_vli_rshift1(exp);
    for(base = 2; base < 0xFFFFFFFFu; base++)
    {
        hecdsa112_vli_clear(z);
        z[0] = base;
        hecdsa112_vli_modpow(curve,tmp,z,exp,curve->p);
        if(hecdsa112_vli_cmp(tmp,minus_one) == 0)
        {
            break;
        }
    }
    if(base == 0xFFFFFFFFu)
    {
        hecdsa112_vli_clear(a);
        return;
    }
    m = s;
    hecdsa112_vli_modpow(curve,c,z,q,curve->p);
    hecdsa112_vli_modpow(curve,t,a,q,curve->p);
    hecdsa112_vli_add(exp,q,one);
    hecdsa112_vli_rshift1(exp);
    hecdsa112_vli_modpow(curve,r,a,exp,curve->p);
    size_t outer_iterations = 0;
    while(hecdsa112_vli_cmp(t,one) != 0)
    {
        if(++outer_iterations > 256)
        {
            hecdsa112_vli_clear(a);
            return;
        }
        size_t i = 1;
        hecdsa112_vli_modSquare_fast(curve,tmp,t);
        while((i < m) && (hecdsa112_vli_cmp(tmp,one) != 0))
        {
            hecdsa112_vli_modSquare_fast(curve,tmp,tmp);
            i++;
        }
        if(i >= m)
        {
            hecdsa112_vli_clear(a);
            return;
        }
        hecdsa112_vli_set(exp,one);
        for(size_t j = 0; j < (m - i - 1); j++)
        {
            hecdsa112_vli_lshift(exp,exp,1);
        }
        hecdsa112_vli_modpow(curve,z,c,exp,curve->p);
        hecdsa112_vli_modSquare_fast(curve,c,z);
        hecdsa112_vli_modMult_fast(curve,tmp,t,c);
        hecdsa112_vli_set(t,tmp);
        hecdsa112_vli_modMult_fast(curve,tmp,r,z);
        hecdsa112_vli_set(r,tmp);
        m = i;
    }
    hecdsa112_vli_set(a,r);
}

static int hecdsa112_ecc_point_decompress(const hecdsa112_curve_t *curve,struct hecdsa112_point_t * point, const uint8_t * compressed)
{
    uint64_t rhs[HECDSA112_NUM_DIGITS];
    uint64_t check[HECDSA112_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    if((point==NULL) || (compressed==NULL))
    {
        return 0;
    }
    if((compressed[0]!=0x02) && (compressed[0]!=0x03))
    {
        return 0;
    }
    hecdsa112_ecc_bytes2native(point->x, compressed + 1);
    if(hecdsa112_vli_cmp(curve->p, point->x) != 1)
    {
        return 0;
    }
    hecdsa112_vli_modSquare_fast(curve,point->y, point->x);
    hecdsa112_vli_modsub(point->y, point->y, curve->a_inv, curve->p);
    hecdsa112_vli_modMult_fast(curve,point->y, point->y, point->x);
    hecdsa112_vli_modadd(point->y, point->y, curve->b, curve->p);
    memcpy(rhs,point->y,sizeof(rhs));
    hecdsa112_mod_sqrt(curve,point->y);
    hecdsa112_vli_modSquare_fast(curve,check,point->y);
    if(hecdsa112_vli_cmp(check,rhs) != 0)
    {
        return 0;
    }
    if((point->y[0] & 0x01) != (compressed[0] & 0x01))
        hecdsa112_vli_sub(point->y, curve->p, point->y);
    return 1;
}

static void hecdsa112_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
    uint64_t product[2 * HECDSA112_NUM_DIGITS];
    uint64_t modmultiple[2 * HECDSA112_NUM_DIGITS];
    unsigned int digitshift, bitshift;
    unsigned int productbits;
    unsigned int modbits = hecdsa112_vli_numbits(mod);

    hecdsa112_vli_mult(product, left, right);
    productbits = hecdsa112_vli_numbits(product + HECDSA112_NUM_DIGITS);
    if(productbits)
        productbits += HECDSA112_NUM_DIGITS * 64;
    else
        productbits = hecdsa112_vli_numbits(product);
    if(productbits < modbits)
    {
        hecdsa112_vli_set(result, product);
        return;
    }
    hecdsa112_vli_clear(modmultiple);
    hecdsa112_vli_clear(modmultiple + HECDSA112_NUM_DIGITS);
    digitshift = (productbits - modbits) / 64;
    bitshift = (productbits - modbits) % 64;
    if(bitshift)
        modmultiple[digitshift + HECDSA112_NUM_DIGITS] = hecdsa112_vli_lshift(modmultiple + digitshift, mod, bitshift);
    else
        hecdsa112_vli_set(modmultiple + digitshift, mod);
    hecdsa112_vli_clear(result);
    result[0] = 1;
    while(productbits > HECDSA112_NUM_DIGITS * 64 || hecdsa112_vli_cmp(modmultiple, mod) >= 0)
    {
        int l_cmp = hecdsa112_vli_cmp(modmultiple + HECDSA112_NUM_DIGITS, product + HECDSA112_NUM_DIGITS);
        if(l_cmp < 0 || (l_cmp == 0 && hecdsa112_vli_cmp(modmultiple, product) <= 0))
        {
            if(hecdsa112_vli_sub(product, product, modmultiple))
                hecdsa112_vli_sub(product + HECDSA112_NUM_DIGITS, product + HECDSA112_NUM_DIGITS, result);
            hecdsa112_vli_sub(product + HECDSA112_NUM_DIGITS, product + HECDSA112_NUM_DIGITS, modmultiple + HECDSA112_NUM_DIGITS);
        }
        uint64_t carry = (modmultiple[HECDSA112_NUM_DIGITS] & 0x01) << 63;
        hecdsa112_vli_rshift1(modmultiple + HECDSA112_NUM_DIGITS);
        hecdsa112_vli_rshift1(modmultiple);
        modmultiple[HECDSA112_NUM_DIGITS - 1] |= carry;
        --productbits;
    }
    hecdsa112_vli_set(result, product);
}

static unsigned int hecdsa112_umax(unsigned int a, unsigned int b)
{
    return (a > b ? a : b);
}

int hecdsa112_ecdh256_keygen(const hecdsa112_curve_t *curve,const hecdsa112_public_key_t public_key, const hecdsa112_private_key_t private_key, hecdsa112_shared_key_t shared_key)
{
    struct hecdsa112_point_t lpublic;
    struct hecdsa112_point_t product;
    struct hecdsa112_point_t order_check;
    uint64_t order[HECDSA112_NUM_DIGITS];
    uint64_t lprivate[HECDSA112_NUM_DIGITS];
    uint64_t lrandom[HECDSA112_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    if(!hecdsa112_get_random_number(lrandom))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA112_SHARED_KEY_SIZE);
        return 0;
    }
    if(!hecdsa112_ecc_point_decompress(curve,&lpublic, public_key))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA112_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa112_ecc_bytes2native(lprivate, private_key);
    if(hecdsa112_vli_iszero(lprivate) || (hecdsa112_vli_cmp(curve->n, lprivate) != 1))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA112_SHARED_KEY_SIZE);
        return 0;
    }
    /*
     * 校验对端公钥位于n阶子群: nQ必须为无穷远点。
     * 对余因子大于1的曲线(如secp112r2)可拒绝小子群点。
     */
    memcpy(order,curve->n,sizeof(order));
    hecdsa112_eccpoint_mult(curve,&order_check,&lpublic,order,NULL);
    bool subgroup_ok=hecdsa112_eccpoint_iszero(&order_check);
    hsecure_zero(&order_check,sizeof(order_check));
    hsecure_zero(order,sizeof(order));
    if(!subgroup_ok)
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA112_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa112_eccpoint_mult(curve,&product, &lpublic, lprivate, lrandom);
    hecdsa112_ecc_native2bytes(shared_key, product.x);
    bool ok=!hecdsa112_eccpoint_iszero(&product);
    if(!ok)
    {
        hsecure_zero(shared_key,HECDSA112_SHARED_KEY_SIZE);
    }
    hsecure_zero(lrandom,sizeof(lrandom));
    hsecure_zero(lprivate,sizeof(lprivate));
    return ok;
}


int hecdsa112_public_key_from_private(const hecdsa112_curve_t *curve,hecdsa112_public_key_t public_key,const hecdsa112_private_key_t private_key)
{
    uint64_t lprivate[HECDSA112_NUM_DIGITS];
    struct hecdsa112_point_t lpublic;
    struct hecdsa112_point_t curve_g;

    if((public_key == NULL) || (private_key == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    hecdsa112_ecc_bytes2native(lprivate,private_key);
    if(hecdsa112_vli_iszero(lprivate) || (hecdsa112_vli_cmp(curve->n,lprivate) != 1))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));
    hecdsa112_eccpoint_mult(curve,&lpublic,&curve_g,lprivate,NULL);
    if(hecdsa112_eccpoint_iszero(&lpublic))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    hecdsa112_ecc_native2bytes(public_key + 1,lpublic.x);
    public_key[0] = 2 + (lpublic.y[0] & 0x01);
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa112_keygen(const hecdsa112_curve_t *curve,hecdsa112_public_key_t public_key, hecdsa112_private_key_t private_key)
{
    uint64_t lprivate[HECDSA112_NUM_DIGITS];
    int retry = 0;

    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    do
    {
        if(!hecdsa112_get_random_number(lprivate) || (retry++ >= HECDSA112_MAX_RETRY))
        {
            hsecure_zero(lprivate,sizeof(lprivate));
            hsecure_zero(private_key,HECDSA112_PRIVATE_KEY_SIZE);
            hsecure_zero(public_key,HECDSA112_PUBLIC_KEY_SIZE);
            return 0;
        }
        hecdsa112_ecc_native2bytes(private_key,lprivate);
    }
    while(!hecdsa112_public_key_from_private(curve,public_key,private_key));
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa112_public_key_decompress(const hecdsa112_curve_t *curve,const hecdsa112_public_key_t public_key,hecdsa112_public_decompress_key_t public_key_decompress)
{
    struct hecdsa112_point_t lpublic;
    if(public_key_decompress==NULL)
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    if(!hecdsa112_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa112_ecc_native2bytes(public_key_decompress, lpublic.x);
    hecdsa112_ecc_native2bytes(public_key_decompress+HECDSA112_BYTES, lpublic.y);

    return 1;
}

int hecdsa112_sign(const hecdsa112_curve_t *curve,const hecdsa112_private_key_t private_key, const hecdsa112_hash_t hash256, hecdsa112_signature_t signature)
{
    uint64_t k[HECDSA112_NUM_DIGITS];
    uint64_t tmp[HECDSA112_NUM_DIGITS];
    uint64_t s[HECDSA112_NUM_DIGITS];
    struct hecdsa112_point_t p;
    int retry = 0;
    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    struct hecdsa112_point_t curve_g;
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));

    hecdsa112_ecc_bytes2native(tmp, private_key);
    if(hecdsa112_vli_iszero(tmp) || (hecdsa112_vli_cmp(curve->n, tmp) != 1))
    {
        hsecure_zero(signature,HECDSA112_SIGNATURE_SIZE);
        hsecure_zero(tmp,sizeof(tmp));
        return 0;
    }

    for(;;)
    {
        if(!hecdsa112_get_random_number(k) || (retry++ >= HECDSA112_MAX_RETRY))
        {
            hsecure_zero(k,sizeof(k));
            hsecure_zero(signature,HECDSA112_SIGNATURE_SIZE);
            return 0;
        }
        if(hecdsa112_vli_iszero(k) || (hecdsa112_vli_cmp(curve->n, k) != 1))
        {
            continue;
        }
        hecdsa112_eccpoint_mult(curve,&p, &curve_g, k, NULL);
        while(hecdsa112_vli_cmp(curve->n, p.x) != 1)
            hecdsa112_vli_sub(p.x, p.x, curve->n);
        if(hecdsa112_vli_iszero(p.x))
        {
            continue;
        }
        hecdsa112_ecc_bytes2native(tmp, private_key);
        hecdsa112_vli_modmult_secret(s, p.x, tmp, curve->n);
        hecdsa112_ecc_hash2native(curve,tmp,hash256);
        hecdsa112_vli_modadd(s, tmp, s, curve->n);
        hecdsa112_vli_modinv_secret(k, k, curve->n);
        hecdsa112_vli_modmult_secret(s, s, k, curve->n);
        if(hecdsa112_vli_iszero(s))
        {
            continue;
        }
        break;
    }
    hecdsa112_ecc_native2bytes(signature, p.x);
    hecdsa112_ecc_native2bytes(signature + HECDSA112_BYTES, s);
    hsecure_zero(k,sizeof(k));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(&p,sizeof(p));

    return 1;
}

int hecdsa112_verify(const hecdsa112_curve_t *curve,const hecdsa112_public_key_t public_key, const hecdsa112_hash_t hash256, const hecdsa112_signature_t signature)
{
    uint64_t u1[HECDSA112_NUM_DIGITS], u2[HECDSA112_NUM_DIGITS];
    uint64_t z[HECDSA112_NUM_DIGITS];
    struct hecdsa112_point_t lpublic, sum;
    uint64_t rx[HECDSA112_NUM_DIGITS];
    uint64_t ry[HECDSA112_NUM_DIGITS];
    uint64_t tx[HECDSA112_NUM_DIGITS];
    uint64_t ty[HECDSA112_NUM_DIGITS];
    uint64_t tz[HECDSA112_NUM_DIGITS];
    uint64_t r[HECDSA112_NUM_DIGITS], s[HECDSA112_NUM_DIGITS];
    int i;
    if(curve==NULL)
    {
        curve=&hecdsa112_curve_secp112r1;
    }
    struct hecdsa112_point_t curve_g;
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));



    if(!hecdsa112_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa112_ecc_bytes2native(r, signature);
    hecdsa112_ecc_bytes2native(s, signature + HECDSA112_BYTES);
    if(hecdsa112_vli_iszero(r) || hecdsa112_vli_iszero(s))
        return 0;
    if(hecdsa112_vli_cmp(curve->n, r) != 1 || hecdsa112_vli_cmp(curve->n, s) != 1)
        return 0;
    hecdsa112_vli_modinv(z, s, curve->n);
    hecdsa112_ecc_hash2native(curve,u1,hash256);
    hecdsa112_vli_modmult(u1, u1, z, curve->n);
    hecdsa112_vli_modmult(u2, r, z, curve->n);
    hecdsa112_vli_set(sum.x, lpublic.x);
    hecdsa112_vli_set(sum.y, lpublic.y);
    hecdsa112_vli_set(tx, curve_g.x);
    hecdsa112_vli_set(ty, curve_g.y);
    hecdsa112_vli_modsub(z, sum.x, tx, curve->p);
    hecdsa112_xycz_add(curve,tx, ty, sum.x, sum.y);
    hecdsa112_vli_modinv(z, z, curve->p);
    hecdsa112_apply_z(curve,sum.x, sum.y, z);
    struct hecdsa112_point_t * points[4] = { NULL, &curve_g, &lpublic, &sum };
    unsigned int numbits = hecdsa112_umax(hecdsa112_vli_numbits(u1), hecdsa112_vli_numbits(u2));
    struct hecdsa112_point_t * point = points[(!!hecdsa112_vli_testbit(u1, numbits - 1)) | ((!!hecdsa112_vli_testbit(u2, numbits - 1)) << 1)];
    hecdsa112_vli_set(rx, point->x);
    hecdsa112_vli_set(ry, point->y);
    hecdsa112_vli_clear(z);
    z[0] = 1;
    for(i = numbits - 2; i >= 0; --i)
    {
        hecdsa112_eccpoint_double_jacobian(curve,rx, ry, z);
        int index = (!!hecdsa112_vli_testbit(u1, i)) | ((!!hecdsa112_vli_testbit(u2, i)) << 1);
        struct hecdsa112_point_t * point = points[index];
        if(point)
        {
            hecdsa112_vli_set(tx, point->x);
            hecdsa112_vli_set(ty, point->y);
            hecdsa112_apply_z(curve,tx, ty, z);
            hecdsa112_vli_modsub(tz, rx, tx, curve->p);
            hecdsa112_xycz_add(curve,tx, ty, rx, ry);
            hecdsa112_vli_modMult_fast(curve,z, z, tz);
        }
    }
    hecdsa112_vli_modinv(z, z, curve->p);
    hecdsa112_apply_z(curve,rx, ry, z);
    while(hecdsa112_vli_cmp(curve->n, rx) != 1)
        hecdsa112_vli_sub(rx, rx, curve->n);
    return (hecdsa112_vli_cmp(rx, r) == 0);
}
