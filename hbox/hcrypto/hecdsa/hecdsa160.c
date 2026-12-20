/***************************************************************
 * Name:      hecdsa160.c
 * Purpose:   实现hecdsa160接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa160.h"
#include "hecdsa160_curve_secp160k1.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../hconstanttime_ecc.h"

#define HECDSA160_NUM_DIGITS        ((HECDSA160_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))
#define HECDSA160_MAX_RETRY         (256)

struct hecdsa160_uint128_t
{
    uint64_t m_low;
    uint64_t m_high;
};

struct hecdsa160_point_t
{
    uint64_t x[HECDSA160_NUM_DIGITS];
    uint64_t y[HECDSA160_NUM_DIGITS];
};

#ifndef HECDSA160_RAND
#include "hdefaults.h"
#endif // HECDSA160_RAND

static int hecdsa160_get_random_number(uint64_t * vli)
{
    uint8_t bytes[HECDSA160_BYTES];
    if(hgetrandom(bytes,sizeof(bytes),0) != (hgetrandom_ssize_t)sizeof(bytes))
    {
        hsecure_zero(bytes,sizeof(bytes));
        return 0;
    }
    memset(vli,0,sizeof(uint64_t)*HECDSA160_NUM_DIGITS);
    for(size_t i=0; i < HECDSA160_BYTES; i++)
    {
        vli[i/8] |= ((uint64_t)bytes[HECDSA160_BYTES-1-i]) << ((i%8)*8);
    }
    hsecure_zero(bytes,sizeof(bytes));
    return 1;
}

static void hecdsa160_vli_clear(uint64_t * vli)
{
    size_t i;

    for(i = 0; i < HECDSA160_NUM_DIGITS; i++)
        vli[i] = 0;
}

static int hecdsa160_vli_iszero(const uint64_t * vli)
{
    uint64_t aggregate = 0;
    size_t i;

    for(i = 0; i < HECDSA160_NUM_DIGITS; i++)
    {
        aggregate |= vli[i];
    }
    return (int)hconstant_time_is_zero_u64(aggregate);
}

static uint64_t hecdsa160_vli_testbit(const uint64_t * vli, unsigned int bit)
{
    return (vli[bit / 64] & ((uint64_t)1 << (bit % 64)));
}

static unsigned int hecdsa160_vli_numdigits(const uint64_t * vli)
{
    int i;

    for(i = HECDSA160_NUM_DIGITS - 1; i >= 0 && vli[i] == 0; --i);
    return (i + 1);
}

static unsigned int hecdsa160_vli_numbits(const uint64_t * vli)
{
    uint64_t digit;
    unsigned int i;
    unsigned int n = hecdsa160_vli_numdigits(vli);

    if(n == 0)
        return 0;
    digit = vli[n - 1];
    for(i = 0; digit; i++)
        digit >>= 1;
    return ((n - 1) * 64 + i);
}

static void hecdsa160_vli_set(uint64_t * dst, const uint64_t * src)
{
    size_t i;

    for(i = 0; i < HECDSA160_NUM_DIGITS; i++)
        dst[i] = src[i];
}

static int hecdsa160_vli_cmp(const uint64_t * left,const uint64_t * right)
{
    uint64_t borrow = 0;
    uint64_t aggregate = 0;
    uint64_t word = 0;
    size_t i;

    for(i = 0; i < HECDSA160_NUM_DIGITS; i++)
    {
        aggregate |= (left[i] ^ right[i]);
        borrow = hct_sub_word(left[i], right[i], borrow, &word);
    }
    uint64_t is_equal = hconstant_time_is_zero_u64(aggregate);
    int64_t sign = (int64_t)1 - (int64_t)(borrow << 1);
    return (int)(sign * (int64_t)(is_equal ^ 1u));
}

static uint64_t hecdsa160_vli_lshift(uint64_t * result,const uint64_t * in, unsigned int shift)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA160_NUM_DIGITS; i++)
    {
        uint64_t temp = in[i];
        result[i] = (temp << shift) | carry;
        carry = temp >> (64 - shift);
    }
    return carry;
}

static void hecdsa160_vli_rshift1(uint64_t * vli)
{
    uint64_t * end = vli;
    uint64_t carry = 0;

    vli += HECDSA160_NUM_DIGITS;
    while(vli-- > end)
    {
        uint64_t temp = *vli;
        *vli = (temp >> 1) | carry;
        carry = temp << 63;
    }
}

static uint64_t hecdsa160_vli_add(uint64_t * result, const uint64_t * left,const uint64_t * right)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA160_NUM_DIGITS; i++)
    {
        carry = hct_add_word(left[i], right[i], carry, &result[i]);
    }
    return carry;
}

static uint64_t hecdsa160_vli_sub(uint64_t * result, const uint64_t * left, const uint64_t * right)
{
    uint64_t borrow = 0;
    size_t i;

    for(i = 0; i < HECDSA160_NUM_DIGITS; i++)
    {
        borrow = hct_sub_word(left[i], right[i], borrow, &result[i]);
    }
    return borrow;
}

static struct hecdsa160_uint128_t hecdsa160_mul_64_64(uint64_t left, uint64_t right)
{
    struct hecdsa160_uint128_t result;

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

static struct hecdsa160_uint128_t hecdsa160_add_128_128(struct hecdsa160_uint128_t a, struct hecdsa160_uint128_t b)
{
    struct hecdsa160_uint128_t result;
    result.m_low = a.m_low + b.m_low;
    result.m_high = a.m_high + b.m_high + (result.m_low < a.m_low);
    return result;
}

static void hecdsa160_vli_mult(uint64_t * result,const uint64_t * left, const uint64_t * right)
{
    struct hecdsa160_uint128_t r01 = { 0, 0 };
    uint64_t r2 = 0;
    unsigned int i, k;

    for(k = 0; k < HECDSA160_NUM_DIGITS * 2 - 1; ++k)
    {
        unsigned int min = (k < HECDSA160_NUM_DIGITS ? 0 : (k + 1) - HECDSA160_NUM_DIGITS);
        for(i = min; i <= k && i < HECDSA160_NUM_DIGITS; i++)
        {
            struct hecdsa160_uint128_t product = hecdsa160_mul_64_64(left[i], right[k - i]);
            r01 = hecdsa160_add_128_128(r01, product);
            r2 += (r01.m_high < product.m_high);
        }
        result[k] = r01.m_low;
        r01.m_low = r01.m_high;
        r01.m_high = r2;
        r2 = 0;
    }
    result[HECDSA160_NUM_DIGITS * 2 - 1] = r01.m_low;
}

static void hecdsa160_vli_modadd(uint64_t * result, const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t sum[HECDSA160_NUM_DIGITS];
    uint64_t difference[HECDSA160_NUM_DIGITS];
    uint64_t carry = hct_mp_add(sum, left, right, HECDSA160_NUM_DIGITS);
    uint64_t borrow = hct_mp_sub(difference, sum, mod, HECDSA160_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64((uint64_t)((carry != 0) || (borrow == 0)));
    hct_mp_select(result, mask, difference, sum, HECDSA160_NUM_DIGITS);
    hsecure_zero(sum, sizeof(sum));
    hsecure_zero(difference, sizeof(difference));
}

static void hecdsa160_vli_modsub(uint64_t * result,const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t difference[HECDSA160_NUM_DIGITS];
    uint64_t added[HECDSA160_NUM_DIGITS];
    uint64_t borrow = hct_mp_sub(difference, left, right, HECDSA160_NUM_DIGITS);
    hct_mp_add(added, difference, mod, HECDSA160_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64(borrow);
    hct_mp_select(result, mask, added, difference, HECDSA160_NUM_DIGITS);
    hsecure_zero(difference, sizeof(difference));
    hsecure_zero(added, sizeof(added));
}

static void hecdsa160_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod);

static void hecdsa160_vli_modMult_fast(const hecdsa160_curve_t *curve,uint64_t * result,const uint64_t * left,const uint64_t * right)
{
    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    hecdsa160_vli_modmult(result,left,right,curve->p);
}

static void hecdsa160_vli_modSquare_fast(const hecdsa160_curve_t *curve,uint64_t * result,const uint64_t * left)
{
    hecdsa160_vli_modMult_fast(curve,result,left,left);
}

static void hecdsa160_vli_modinv(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
    uint64_t a[HECDSA160_NUM_DIGITS], b[HECDSA160_NUM_DIGITS], u[HECDSA160_NUM_DIGITS], v[HECDSA160_NUM_DIGITS];
    uint64_t carry;
    int cmpresult;

    if(hecdsa160_vli_iszero(input))
    {
        hecdsa160_vli_clear(result);
        return;
    }
    hecdsa160_vli_set(a, input);
    hecdsa160_vli_set(b, mod);
    hecdsa160_vli_clear(u);
    u[0] = 1;
    hecdsa160_vli_clear(v);

    while((cmpresult = hecdsa160_vli_cmp(a, b)) != 0)
    {
        carry = 0;
        if(!(a[0] & 1))
        {
            hecdsa160_vli_rshift1(a);
            if(u[0] & 1)
                carry = hecdsa160_vli_add(u, u, mod);
            hecdsa160_vli_rshift1(u);
            if(carry)
                u[HECDSA160_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(!(b[0] & 1))
        {
            hecdsa160_vli_rshift1(b);
            if(v[0] & 1)
                carry = hecdsa160_vli_add(v, v, mod);
            hecdsa160_vli_rshift1(v);
            if(carry)
                v[HECDSA160_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(cmpresult > 0)
        {
            hecdsa160_vli_sub(a, a, b);
            hecdsa160_vli_rshift1(a);
            if(hecdsa160_vli_cmp(u, v) < 0)
                hecdsa160_vli_add(u, u, mod);
            hecdsa160_vli_sub(u, u, v);
            if(u[0] & 1)
                carry = hecdsa160_vli_add(u, u, mod);
            hecdsa160_vli_rshift1(u);
            if(carry)
                u[HECDSA160_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else
        {
            hecdsa160_vli_sub(b, b, a);
            hecdsa160_vli_rshift1(b);
            if(hecdsa160_vli_cmp(v, u) < 0)
                hecdsa160_vli_add(v, v, mod);
            hecdsa160_vli_sub(v, v, u);
            if(v[0] & 1)
                carry = hecdsa160_vli_add(v, v, mod);
            hecdsa160_vli_rshift1(v);
            if(carry)
                v[HECDSA160_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
    }
    hecdsa160_vli_set(result, u);
}

static void hecdsa160_vli_modmult_secret(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modmul(result,left,right,mod,HECDSA160_NUM_DIGITS);
#else
    hecdsa160_vli_modmult(result,left,right,mod);
#endif
}

static void hecdsa160_vli_modinv_secret(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modinv(result,input,mod,HECDSA160_NUM_DIGITS);
#else
    hecdsa160_vli_modinv(result,input,mod);
#endif
}

static int hecdsa160_eccpoint_iszero(struct hecdsa160_point_t * point)
{
    return (hecdsa160_vli_iszero(point->x) && hecdsa160_vli_iszero(point->y));
}

static void hecdsa160_eccpoint_double_jacobian(const hecdsa160_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z1)
{
    uint64_t a[HECDSA160_NUM_DIGITS];
    uint64_t A[HECDSA160_NUM_DIGITS];
    uint64_t B[HECDSA160_NUM_DIGITS];
    uint64_t C[HECDSA160_NUM_DIGITS];
    uint64_t D[HECDSA160_NUM_DIGITS];
    uint64_t E[HECDSA160_NUM_DIGITS];
    uint64_t F[HECDSA160_NUM_DIGITS];
    uint64_t tmp[HECDSA160_NUM_DIGITS];
    uint64_t tmp2[HECDSA160_NUM_DIGITS];
    uint64_t X3[HECDSA160_NUM_DIGITS];
    uint64_t Y3[HECDSA160_NUM_DIGITS];
    uint64_t Z3[HECDSA160_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    if(hecdsa160_vli_iszero(z1) || hecdsa160_vli_iszero(y1))
    {
        return;
    }

    if(hecdsa160_vli_iszero(curve->a_inv))
    {
        hecdsa160_vli_clear(a);
    }
    else
    {
        hecdsa160_vli_sub(a,curve->p,curve->a_inv);
    }

    hecdsa160_vli_modSquare_fast(curve,A,x1);
    hecdsa160_vli_modSquare_fast(curve,B,y1);
    hecdsa160_vli_modSquare_fast(curve,C,B);

    hecdsa160_vli_modadd(tmp,x1,B,curve->p);
    hecdsa160_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa160_vli_modsub(tmp,tmp,A,curve->p);
    hecdsa160_vli_modsub(tmp,tmp,C,curve->p);
    hecdsa160_vli_modadd(D,tmp,tmp,curve->p);

    hecdsa160_vli_modSquare_fast(curve,tmp,z1);
    hecdsa160_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa160_vli_modMult_fast(curve,tmp,a,tmp);
    hecdsa160_vli_modadd(E,A,A,curve->p);
    hecdsa160_vli_modadd(E,E,A,curve->p);
    hecdsa160_vli_modadd(E,E,tmp,curve->p);
    hecdsa160_vli_modSquare_fast(curve,F,E);

    hecdsa160_vli_modadd(tmp,D,D,curve->p);
    hecdsa160_vli_modsub(X3,F,tmp,curve->p);

    hecdsa160_vli_modsub(tmp,D,X3,curve->p);
    hecdsa160_vli_modMult_fast(curve,tmp,E,tmp);
    hecdsa160_vli_modadd(tmp2,C,C,curve->p);
    hecdsa160_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa160_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa160_vli_modsub(Y3,tmp,tmp2,curve->p);

    hecdsa160_vli_modMult_fast(curve,tmp,y1,z1);
    hecdsa160_vli_modadd(Z3,tmp,tmp,curve->p);

    hecdsa160_vli_set(x1,X3);
    hecdsa160_vli_set(y1,Y3);
    hecdsa160_vli_set(z1,Z3);
}

static void hecdsa160_apply_z(const hecdsa160_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z)
{
    uint64_t t1[HECDSA160_NUM_DIGITS];

    hecdsa160_vli_modSquare_fast(curve,t1, z);
    hecdsa160_vli_modMult_fast(curve,x1, x1, t1);
    hecdsa160_vli_modMult_fast(curve,t1, t1, z);
    hecdsa160_vli_modMult_fast(curve,y1, y1, t1);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa160_xycz_initial_double(const hecdsa160_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2, uint64_t * initialz)
{
    uint64_t z[HECDSA160_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }

    hecdsa160_vli_set(x2, x1);
    hecdsa160_vli_set(y2, y1);
    hecdsa160_vli_clear(z);
    z[0] = 1;
    if(initialz)
        hecdsa160_vli_set(z, initialz);
    hecdsa160_apply_z(curve,x1, y1, z);
    hecdsa160_eccpoint_double_jacobian(curve,x1, y1, z);
    hecdsa160_apply_z(curve,x2, y2, z);
}
#endif


static void hecdsa160_xycz_add(const hecdsa160_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA160_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }

    hecdsa160_vli_modsub(t5, x2, x1, curve->p);
    hecdsa160_vli_modSquare_fast(curve,t5, t5);
    hecdsa160_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa160_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa160_vli_modsub(y2, y2, y1, curve->p);
    hecdsa160_vli_modSquare_fast(curve,t5, y2);
    hecdsa160_vli_modsub(t5, t5, x1, curve->p);
    hecdsa160_vli_modsub(t5, t5, x2, curve->p);
    hecdsa160_vli_modsub(x2, x2, x1, curve->p);
    hecdsa160_vli_modMult_fast(curve,y1, y1, x2);
    hecdsa160_vli_modsub(x2, x1, t5, curve->p);
    hecdsa160_vli_modMult_fast(curve,y2, y2, x2);
    hecdsa160_vli_modsub(y2, y2, y1, curve->p);
    hecdsa160_vli_set(x2, t5);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa160_xycz_addc(const hecdsa160_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA160_NUM_DIGITS];
    uint64_t t6[HECDSA160_NUM_DIGITS];
    uint64_t t7[HECDSA160_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }

    hecdsa160_vli_modsub(t5, x2, x1, curve->p);
    hecdsa160_vli_modSquare_fast(curve,t5, t5);
    hecdsa160_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa160_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa160_vli_modadd(t5, y2, y1, curve->p);
    hecdsa160_vli_modsub(y2, y2, y1, curve->p);
    hecdsa160_vli_modsub(t6, x2, x1, curve->p);
    hecdsa160_vli_modMult_fast(curve,y1, y1, t6);
    hecdsa160_vli_modadd(t6, x1, x2, curve->p);
    hecdsa160_vli_modSquare_fast(curve,x2, y2);
    hecdsa160_vli_modsub(x2, x2, t6, curve->p);
    hecdsa160_vli_modsub(t7, x1, x2, curve->p);
    hecdsa160_vli_modMult_fast(curve,y2, y2, t7);
    hecdsa160_vli_modsub(y2, y2, y1, curve->p);
    hecdsa160_vli_modSquare_fast(curve,t7, t5);
    hecdsa160_vli_modsub(t7, t7, t6, curve->p);
    hecdsa160_vli_modsub(t6, t7, x1, curve->p);
    hecdsa160_vli_modMult_fast(curve,t6, t6, t5);
    hecdsa160_vli_modsub(y1, t6, y1, curve->p);
    hecdsa160_vli_set(x1, t7);
}
#endif


static void hecdsa160_eccpoint_mult(const hecdsa160_curve_t *curve,struct hecdsa160_point_t * result, struct hecdsa160_point_t * point, uint64_t * scalar, uint64_t * initialz)
{
    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160r1;
    }
#if HECDSA_CONSTANT_TIME
    (void)hct_ecc_scalar_mul(curve->p,curve->a_inv,HECDSA160_NUM_DIGITS,HECDSA160_BYTES*8,point->x,point->y,scalar,initialz,result->x,result->y);
#else

    if(hecdsa160_vli_iszero(scalar))
    {
        hecdsa160_vli_clear(result->x);
        hecdsa160_vli_clear(result->y);
        return;
    }
    if((hecdsa160_vli_numbits(scalar)==1) && (scalar[0]==1))
    {
        hecdsa160_vli_set(result->x,point->x);
        hecdsa160_vli_set(result->y,point->y);
        return;
    }

    uint64_t Rx[2][HECDSA160_NUM_DIGITS];
    uint64_t Ry[2][HECDSA160_NUM_DIGITS];
    uint64_t z[HECDSA160_NUM_DIGITS];
    int i, nb;

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }

    hecdsa160_vli_set(Rx[1], point->x);
    hecdsa160_vli_set(Ry[1], point->y);
    hecdsa160_xycz_initial_double(curve,Rx[1], Ry[1], Rx[0], Ry[0], initialz);
    for(i = hecdsa160_vli_numbits(scalar) - 2; i > 0; --i)
    {
        nb = !hecdsa160_vli_testbit(scalar, i);
        hecdsa160_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
        hecdsa160_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    }
    nb = !hecdsa160_vli_testbit(scalar, 0);
    hecdsa160_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
    hecdsa160_vli_modsub(z, Rx[1], Rx[0], curve->p);
    hecdsa160_vli_modMult_fast(curve,z, z, Ry[1 - nb]);
    hecdsa160_vli_modMult_fast(curve,z, z, point->x);
    hecdsa160_vli_modinv(z, z, curve->p);
    hecdsa160_vli_modMult_fast(curve,z, z, point->y);
    hecdsa160_vli_modMult_fast(curve,z, z, Rx[1 - nb]);
    hecdsa160_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    hecdsa160_apply_z(curve,Rx[0], Ry[0], z);
    hecdsa160_vli_set(result->x, Rx[0]);
    hecdsa160_vli_set(result->y, Ry[0]);

#endif
}

static void hecdsa160_ecc_bytes2native_n(uint64_t * native, const uint8_t * bytes,size_t length)
{
    memset(native,0,sizeof(uint64_t)*HECDSA160_NUM_DIGITS);
    for(size_t i=0; i < length; i++)
    {
        native[i/8] |= ((uint64_t)bytes[length-1-i]) << ((i%8)*8);
    }
}

static void hecdsa160_ecc_native2bytes_n(uint8_t * bytes, const uint64_t * native,size_t length)
{
    for(size_t i=0; i < length; i++)
    {
        bytes[length-1-i] = (uint8_t)(native[i/8] >> ((i%8)*8));
    }
}

static void hecdsa160_ecc_bytes2native(uint64_t * native, const uint8_t * bytes)
{
    hecdsa160_ecc_bytes2native_n(native,bytes,HECDSA160_BYTES);
}

static void hecdsa160_ecc_native2bytes(uint8_t * bytes, const uint64_t * native)
{
    hecdsa160_ecc_native2bytes_n(bytes,native,HECDSA160_BYTES);
}

/*
 * 将任意长度的哈希转换为内部表示：按FIPS 186-4取哈希最左侧的
 * min(哈希位数,阶n位数)位。哈希长度超过内部字长时只需左侧部分。
 */
static void hecdsa160_ecc_hash2native(const hecdsa160_curve_t *curve,uint64_t * native,const uint8_t * hash,size_t hash_length)
{
    size_t loaded=hash_length;
    const size_t max_bytes=HECDSA160_NUM_DIGITS*sizeof(uint64_t);
    if(loaded>max_bytes)
    {
        loaded=max_bytes;
    }
    hecdsa160_ecc_bytes2native_n(native,hash,loaded);
    unsigned int nbits=hecdsa160_vli_numbits(curve->n);
    unsigned int hbits=(unsigned int)(loaded*8);
    if(hbits > nbits)
    {
        unsigned int shift=hbits-nbits;
        while(shift--)
        {
            hecdsa160_vli_rshift1(native);
        }
    }
}

static void hecdsa160_vli_modpow(const hecdsa160_curve_t *curve,uint64_t * result,const uint64_t * base,const uint64_t * exponent,const uint64_t * modulus)
{
    uint64_t tmp[HECDSA160_NUM_DIGITS];
    (void)modulus;
    int bits = (int)hecdsa160_vli_numbits(exponent);
    hecdsa160_vli_clear(result);
    result[0] = 1;
    for(int i = bits - 1; i >= 0; --i)
    {
        hecdsa160_vli_modSquare_fast(curve,tmp,result);
        hecdsa160_vli_set(result,tmp);
        if(hecdsa160_vli_testbit(exponent,i))
        {
            hecdsa160_vli_modMult_fast(curve,tmp,result,base);
            hecdsa160_vli_set(result,tmp);
        }
    }
}

static void hecdsa160_mod_sqrt(const hecdsa160_curve_t *curve,uint64_t * a)
{
    uint64_t p_minus_1[HECDSA160_NUM_DIGITS];
    uint64_t q[HECDSA160_NUM_DIGITS];
    uint64_t z[HECDSA160_NUM_DIGITS];
    uint64_t c[HECDSA160_NUM_DIGITS];
    uint64_t t[HECDSA160_NUM_DIGITS];
    uint64_t r[HECDSA160_NUM_DIGITS];
    uint64_t tmp[HECDSA160_NUM_DIGITS];
    uint64_t exp[HECDSA160_NUM_DIGITS];
    uint64_t one[HECDSA160_NUM_DIGITS];
    uint64_t zero[HECDSA160_NUM_DIGITS];
    uint64_t minus_one[HECDSA160_NUM_DIGITS];
    size_t s;
    size_t m;
    uint32_t base;

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    hecdsa160_vli_clear(one);
    one[0] = 1;
    hecdsa160_vli_clear(zero);
    hecdsa160_vli_sub(p_minus_1,curve->p,one);
    if((curve->p[0] & 3) == 3)
    {
        uint64_t carry = hecdsa160_vli_add(exp,curve->p,one);
        hecdsa160_vli_rshift1(exp);
        if(carry)
            exp[HECDSA160_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        hecdsa160_vli_rshift1(exp);
        hecdsa160_vli_modpow(curve,tmp,a,exp,curve->p);
        hecdsa160_vli_set(a,tmp);
        return;
    }
    s = 0;
    hecdsa160_vli_set(q,p_minus_1);
    while(!hecdsa160_vli_testbit(q,0))
    {
        hecdsa160_vli_rshift1(q);
        s++;
    }
    hecdsa160_vli_sub(minus_one,curve->p,one);
    hecdsa160_vli_set(exp,p_minus_1);
    hecdsa160_vli_rshift1(exp);
    for(base = 2; base < 0xFFFFFFFFu; base++)
    {
        hecdsa160_vli_clear(z);
        z[0] = base;
        hecdsa160_vli_modpow(curve,tmp,z,exp,curve->p);
        if(hecdsa160_vli_cmp(tmp,minus_one) == 0)
        {
            break;
        }
    }
    if(base == 0xFFFFFFFFu)
    {
        hecdsa160_vli_clear(a);
        return;
    }
    m = s;
    hecdsa160_vli_modpow(curve,c,z,q,curve->p);
    hecdsa160_vli_modpow(curve,t,a,q,curve->p);
    hecdsa160_vli_add(exp,q,one);
    hecdsa160_vli_rshift1(exp);
    hecdsa160_vli_modpow(curve,r,a,exp,curve->p);
    size_t outer_iterations = 0;
    while(hecdsa160_vli_cmp(t,one) != 0)
    {
        if(++outer_iterations > 256)
        {
            hecdsa160_vli_clear(a);
            return;
        }
        size_t i = 1;
        hecdsa160_vli_modSquare_fast(curve,tmp,t);
        while((i < m) && (hecdsa160_vli_cmp(tmp,one) != 0))
        {
            hecdsa160_vli_modSquare_fast(curve,tmp,tmp);
            i++;
        }
        if(i >= m)
        {
            hecdsa160_vli_clear(a);
            return;
        }
        hecdsa160_vli_set(exp,one);
        for(size_t j = 0; j < (m - i - 1); j++)
        {
            hecdsa160_vli_lshift(exp,exp,1);
        }
        hecdsa160_vli_modpow(curve,z,c,exp,curve->p);
        hecdsa160_vli_modSquare_fast(curve,c,z);
        hecdsa160_vli_modMult_fast(curve,tmp,t,c);
        hecdsa160_vli_set(t,tmp);
        hecdsa160_vli_modMult_fast(curve,tmp,r,z);
        hecdsa160_vli_set(r,tmp);
        m = i;
    }
    hecdsa160_vli_set(a,r);
}

static int hecdsa160_ecc_point_decompress(const hecdsa160_curve_t *curve,struct hecdsa160_point_t * point, const uint8_t * compressed)
{
    uint64_t rhs[HECDSA160_NUM_DIGITS];
    uint64_t check[HECDSA160_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    if((point==NULL) || (compressed==NULL))
    {
        return 0;
    }
    if((compressed[0]!=0x02) && (compressed[0]!=0x03))
    {
        return 0;
    }
    hecdsa160_ecc_bytes2native(point->x, compressed + 1);
    if(hecdsa160_vli_cmp(curve->p, point->x) != 1)
    {
        return 0;
    }
    hecdsa160_vli_modSquare_fast(curve,point->y, point->x);
    hecdsa160_vli_modsub(point->y, point->y, curve->a_inv, curve->p);
    hecdsa160_vli_modMult_fast(curve,point->y, point->y, point->x);
    hecdsa160_vli_modadd(point->y, point->y, curve->b, curve->p);
    memcpy(rhs,point->y,sizeof(rhs));
    hecdsa160_mod_sqrt(curve,point->y);
    hecdsa160_vli_modSquare_fast(curve,check,point->y);
    if(hecdsa160_vli_cmp(check,rhs) != 0)
    {
        return 0;
    }
    if((point->y[0] & 0x01) != (compressed[0] & 0x01))
        hecdsa160_vli_sub(point->y, curve->p, point->y);
    return 1;
}

static void hecdsa160_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
    uint64_t product[2 * HECDSA160_NUM_DIGITS];
    uint64_t modmultiple[2 * HECDSA160_NUM_DIGITS];
    unsigned int digitshift, bitshift;
    unsigned int productbits;
    unsigned int modbits = hecdsa160_vli_numbits(mod);

    hecdsa160_vli_mult(product, left, right);
    productbits = hecdsa160_vli_numbits(product + HECDSA160_NUM_DIGITS);
    if(productbits)
        productbits += HECDSA160_NUM_DIGITS * 64;
    else
        productbits = hecdsa160_vli_numbits(product);
    if(productbits < modbits)
    {
        hecdsa160_vli_set(result, product);
        return;
    }
    hecdsa160_vli_clear(modmultiple);
    hecdsa160_vli_clear(modmultiple + HECDSA160_NUM_DIGITS);
    digitshift = (productbits - modbits) / 64;
    bitshift = (productbits - modbits) % 64;
    if(bitshift)
        modmultiple[digitshift + HECDSA160_NUM_DIGITS] = hecdsa160_vli_lshift(modmultiple + digitshift, mod, bitshift);
    else
        hecdsa160_vli_set(modmultiple + digitshift, mod);
    hecdsa160_vli_clear(result);
    result[0] = 1;
    while(productbits > HECDSA160_NUM_DIGITS * 64 || hecdsa160_vli_cmp(modmultiple, mod) >= 0)
    {
        int l_cmp = hecdsa160_vli_cmp(modmultiple + HECDSA160_NUM_DIGITS, product + HECDSA160_NUM_DIGITS);
        if(l_cmp < 0 || (l_cmp == 0 && hecdsa160_vli_cmp(modmultiple, product) <= 0))
        {
            if(hecdsa160_vli_sub(product, product, modmultiple))
                hecdsa160_vli_sub(product + HECDSA160_NUM_DIGITS, product + HECDSA160_NUM_DIGITS, result);
            hecdsa160_vli_sub(product + HECDSA160_NUM_DIGITS, product + HECDSA160_NUM_DIGITS, modmultiple + HECDSA160_NUM_DIGITS);
        }
        uint64_t carry = (modmultiple[HECDSA160_NUM_DIGITS] & 0x01) << 63;
        hecdsa160_vli_rshift1(modmultiple + HECDSA160_NUM_DIGITS);
        hecdsa160_vli_rshift1(modmultiple);
        modmultiple[HECDSA160_NUM_DIGITS - 1] |= carry;
        --productbits;
    }
    hecdsa160_vli_set(result, product);
}

static unsigned int hecdsa160_umax(unsigned int a, unsigned int b)
{
    return (a > b ? a : b);
}

int hecdsa160_ecdh256_keygen(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key, const hecdsa160_private_key_t private_key, hecdsa160_shared_key_t shared_key)
{
    struct hecdsa160_point_t lpublic;
    struct hecdsa160_point_t product;
    uint64_t lprivate[HECDSA160_NUM_DIGITS];
    uint64_t lrandom[HECDSA160_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    if(!hecdsa160_get_random_number(lrandom))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA160_SHARED_KEY_SIZE);
        return 0;
    }
    if(!hecdsa160_ecc_point_decompress(curve,&lpublic, public_key))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA160_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa160_ecc_bytes2native(lprivate, private_key);
    if(hecdsa160_vli_iszero(lprivate) || (hecdsa160_vli_cmp(curve->n, lprivate) != 1))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA160_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa160_eccpoint_mult(curve,&product, &lpublic, lprivate, lrandom);
    hecdsa160_ecc_native2bytes(shared_key, product.x);
    bool ok=!hecdsa160_eccpoint_iszero(&product);
    if(!ok)
    {
        hsecure_zero(shared_key,HECDSA160_SHARED_KEY_SIZE);
    }
    hsecure_zero(lrandom,sizeof(lrandom));
    hsecure_zero(lprivate,sizeof(lprivate));
    return ok;
}


int hecdsa160_public_key_from_private(const hecdsa160_curve_t *curve,hecdsa160_public_key_t public_key,const hecdsa160_private_key_t private_key)
{
    uint64_t lprivate[HECDSA160_NUM_DIGITS];
    struct hecdsa160_point_t lpublic;
    struct hecdsa160_point_t curve_g;

    if((public_key == NULL) || (private_key == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    hecdsa160_ecc_bytes2native(lprivate,private_key);
    if(hecdsa160_vli_iszero(lprivate) || (hecdsa160_vli_cmp(curve->n,lprivate) != 1))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));
    hecdsa160_eccpoint_mult(curve,&lpublic,&curve_g,lprivate,NULL);
    if(hecdsa160_eccpoint_iszero(&lpublic))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    hecdsa160_ecc_native2bytes(public_key + 1,lpublic.x);
    public_key[0] = 2 + (lpublic.y[0] & 0x01);
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa160_keygen(const hecdsa160_curve_t *curve,hecdsa160_public_key_t public_key, hecdsa160_private_key_t private_key)
{
    uint64_t lprivate[HECDSA160_NUM_DIGITS];
    int retry = 0;

    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    do
    {
        if(!hecdsa160_get_random_number(lprivate) || (retry++ >= HECDSA160_MAX_RETRY))
        {
            hsecure_zero(lprivate,sizeof(lprivate));
            hsecure_zero(private_key,HECDSA160_PRIVATE_KEY_SIZE);
            hsecure_zero(public_key,HECDSA160_PUBLIC_KEY_SIZE);
            return 0;
        }
        hecdsa160_ecc_native2bytes(private_key,lprivate);
    }
    while(!hecdsa160_public_key_from_private(curve,public_key,private_key));
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa160_public_key_decompress(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key,hecdsa160_public_decompress_key_t public_key_decompress)
{
    struct hecdsa160_point_t lpublic;
    if(public_key_decompress==NULL)
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    if(!hecdsa160_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa160_ecc_native2bytes(public_key_decompress, lpublic.x);
    hecdsa160_ecc_native2bytes(public_key_decompress+HECDSA160_BYTES, lpublic.y);

    return 1;
}

/*
 * 通用签名实现。
 * signature_width为r、s各自的编码字节数：固定接口为HECDSA160_BYTES(20字节)，
 * 扩展接口为HECDSA160_MAX_BYTES(21字节，可容纳161位阶的r/s)。
 * 当r或s超出signature_width可表示范围时重新选择k，绝不静默截断。
 */
static int hecdsa160_sign_internal(const hecdsa160_curve_t *curve,const hecdsa160_private_key_t private_key, const uint8_t *hash,size_t hash_length, uint8_t *signature,size_t signature_width)
{
    uint64_t k[HECDSA160_NUM_DIGITS];
    uint64_t tmp[HECDSA160_NUM_DIGITS];
    uint64_t s[HECDSA160_NUM_DIGITS];
    struct hecdsa160_point_t p;
    struct hecdsa160_point_t curve_g;
    int retry = 0;
    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    if((signature==NULL) || (hash==NULL) || (hash_length==0) || (private_key==NULL)
            || (signature_width<HECDSA160_BYTES) || (signature_width>HECDSA160_MAX_BYTES))
    {
        return 0;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));

    hecdsa160_ecc_bytes2native(tmp, private_key);
    if(hecdsa160_vli_iszero(tmp) || (hecdsa160_vli_cmp(curve->n, tmp) != 1))
    {
        hsecure_zero(signature,signature_width*2);
        hsecure_zero(tmp,sizeof(tmp));
        return 0;
    }

    for(;;)
    {
        if(!hecdsa160_get_random_number(k) || (retry++ >= HECDSA160_MAX_RETRY))
        {
            hsecure_zero(k,sizeof(k));
            hsecure_zero(signature,signature_width*2);
            return 0;
        }
        if(hecdsa160_vli_iszero(k) || (hecdsa160_vli_cmp(curve->n, k) != 1))
        {
            hecdsa160_vli_clear(p.x);
            continue;
        }
        hecdsa160_eccpoint_mult(curve,&p, &curve_g, k, NULL);
        while(hecdsa160_vli_cmp(curve->n, p.x) != 1)
            hecdsa160_vli_sub(p.x, p.x, curve->n);
        if(hecdsa160_vli_iszero(p.x))
        {
            continue;
        }
        if(hecdsa160_vli_numbits(p.x) > (unsigned int)(signature_width*8))
        {
            /* r无法用固定宽度表示，重新选择k而不是截断 */
            continue;
        }
        hecdsa160_ecc_bytes2native(tmp, private_key);
        hecdsa160_vli_modmult_secret(s, p.x, tmp, curve->n);
        hecdsa160_ecc_hash2native(curve,tmp,hash,hash_length);
        hecdsa160_vli_modadd(s, tmp, s, curve->n);
        hecdsa160_vli_modinv_secret(k, k, curve->n);
        hecdsa160_vli_modmult_secret(s, s, k, curve->n);
        if(hecdsa160_vli_iszero(s))
        {
            continue;
        }
        if(hecdsa160_vli_numbits(s) > (unsigned int)(signature_width*8))
        {
            /* s无法用固定宽度表示，重新选择k而不是截断 */
            continue;
        }
        break;
    }
    hecdsa160_ecc_native2bytes_n(signature, p.x, signature_width);
    hecdsa160_ecc_native2bytes_n(signature + signature_width, s, signature_width);
    hsecure_zero(k,sizeof(k));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(&p,sizeof(p));

    return 1;
}

int hecdsa160_sign(const hecdsa160_curve_t *curve,const hecdsa160_private_key_t private_key, const hecdsa160_hash_t hash256, hecdsa160_signature_t signature)
{
    return hecdsa160_sign_internal(curve,private_key,hash256,HECDSA160_BYTES,signature,HECDSA160_BYTES);
}

int hecdsa160_sign_ex(const hecdsa160_curve_t *curve,const hecdsa160_private_key_t private_key,const uint8_t *hash,size_t hash_length,hecdsa160_signature_ex_t signature)
{
    return hecdsa160_sign_internal(curve,private_key,hash,hash_length,signature,HECDSA160_MAX_BYTES);
}

static int hecdsa160_verify_internal(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key, const uint8_t *hash,size_t hash_length, const uint8_t *signature,size_t signature_width)
{
    uint64_t u1[HECDSA160_NUM_DIGITS], u2[HECDSA160_NUM_DIGITS];
    uint64_t z[HECDSA160_NUM_DIGITS];
    struct hecdsa160_point_t lpublic, sum;
    uint64_t rx[HECDSA160_NUM_DIGITS];
    uint64_t ry[HECDSA160_NUM_DIGITS];
    uint64_t tx[HECDSA160_NUM_DIGITS];
    uint64_t ty[HECDSA160_NUM_DIGITS];
    uint64_t tz[HECDSA160_NUM_DIGITS];
    uint64_t r[HECDSA160_NUM_DIGITS], s[HECDSA160_NUM_DIGITS];
    struct hecdsa160_point_t curve_g;
    int i;
    if(curve==NULL)
    {
        curve=&hecdsa160_curve_secp160k1;
    }
    if((public_key==NULL) || (signature==NULL) || (hash==NULL) || (hash_length==0)
            || (signature_width<HECDSA160_BYTES) || (signature_width>HECDSA160_MAX_BYTES))
    {
        return 0;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));

    if(!hecdsa160_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa160_ecc_bytes2native_n(r, signature, signature_width);
    hecdsa160_ecc_bytes2native_n(s, signature + signature_width, signature_width);
    if(hecdsa160_vli_iszero(r) || hecdsa160_vli_iszero(s))
        return 0;
    if(hecdsa160_vli_cmp(curve->n, r) != 1 || hecdsa160_vli_cmp(curve->n, s) != 1)
        return 0;
    hecdsa160_vli_modinv(z, s, curve->n);
    hecdsa160_ecc_hash2native(curve,u1,hash,hash_length);
    hecdsa160_vli_modmult(u1, u1, z, curve->n);
    hecdsa160_vli_modmult(u2, r, z, curve->n);
    hecdsa160_vli_set(sum.x, lpublic.x);
    hecdsa160_vli_set(sum.y, lpublic.y);
    hecdsa160_vli_set(tx, curve_g.x);
    hecdsa160_vli_set(ty, curve_g.y);
    hecdsa160_vli_modsub(z, sum.x, tx, curve->p);
    hecdsa160_xycz_add(curve,tx, ty, sum.x, sum.y);
    hecdsa160_vli_modinv(z, z, curve->p);
    hecdsa160_apply_z(curve,sum.x, sum.y, z);
    struct hecdsa160_point_t * points[4] = { NULL, &curve_g, &lpublic, &sum };
    unsigned int numbits = hecdsa160_umax(hecdsa160_vli_numbits(u1), hecdsa160_vli_numbits(u2));
    struct hecdsa160_point_t * point = points[(!!hecdsa160_vli_testbit(u1, numbits - 1)) | ((!!hecdsa160_vli_testbit(u2, numbits - 1)) << 1)];
    hecdsa160_vli_set(rx, point->x);
    hecdsa160_vli_set(ry, point->y);
    hecdsa160_vli_clear(z);
    z[0] = 1;
    for(i = numbits - 2; i >= 0; --i)
    {
        hecdsa160_eccpoint_double_jacobian(curve,rx, ry, z);
        int index = (!!hecdsa160_vli_testbit(u1, i)) | ((!!hecdsa160_vli_testbit(u2, i)) << 1);
        struct hecdsa160_point_t * point = points[index];
        if(point)
        {
            hecdsa160_vli_set(tx, point->x);
            hecdsa160_vli_set(ty, point->y);
            hecdsa160_apply_z(curve,tx, ty, z);
            hecdsa160_vli_modsub(tz, rx, tx, curve->p);
            hecdsa160_xycz_add(curve,tx, ty, rx, ry);
            hecdsa160_vli_modMult_fast(curve,z, z, tz);
        }
    }
    hecdsa160_vli_modinv(z, z, curve->p);
    hecdsa160_apply_z(curve,rx, ry, z);
    while(hecdsa160_vli_cmp(curve->n, rx) != 1)
        hecdsa160_vli_sub(rx, rx, curve->n);
    return (hecdsa160_vli_cmp(rx, r) == 0);
}

int hecdsa160_verify(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key, const hecdsa160_hash_t hash256, const hecdsa160_signature_t signature)
{
    return hecdsa160_verify_internal(curve,public_key,hash256,HECDSA160_BYTES,signature,HECDSA160_BYTES);
}

int hecdsa160_verify_ex(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key,const uint8_t *hash,size_t hash_length,const hecdsa160_signature_ex_t signature)
{
    return hecdsa160_verify_internal(curve,public_key,hash,hash_length,signature,HECDSA160_MAX_BYTES);
}
