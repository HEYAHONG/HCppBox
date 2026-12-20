/***************************************************************
 * Name:      hecdsa320.c
 * Purpose:   实现hecdsa320接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa320.h"
#include "hecdsa320_curve_brainpoolP320r1.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../hconstanttime_ecc.h"

#define HECDSA320_NUM_DIGITS        ((HECDSA320_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))
#define HECDSA320_MAX_RETRY         (256)

struct hecdsa320_uint128_t
{
    uint64_t m_low;
    uint64_t m_high;
};

struct hecdsa320_point_t
{
    uint64_t x[HECDSA320_NUM_DIGITS];
    uint64_t y[HECDSA320_NUM_DIGITS];
};

#ifndef HECDSA320_RAND
#include "hdefaults.h"
#endif // HECDSA320_RAND

static int hecdsa320_get_random_number(uint64_t * vli)
{
    uint8_t bytes[HECDSA320_BYTES];
    if(hgetrandom(bytes,sizeof(bytes),0) != (hgetrandom_ssize_t)sizeof(bytes))
    {
        hsecure_zero(bytes,sizeof(bytes));
        return 0;
    }
    memset(vli,0,sizeof(uint64_t)*HECDSA320_NUM_DIGITS);
    for(size_t i=0; i < HECDSA320_BYTES; i++)
    {
        vli[i/8] |= ((uint64_t)bytes[HECDSA320_BYTES-1-i]) << ((i%8)*8);
    }
    hsecure_zero(bytes,sizeof(bytes));
    return 1;
}

static void hecdsa320_vli_clear(uint64_t * vli)
{
    size_t i;

    for(i = 0; i < HECDSA320_NUM_DIGITS; i++)
        vli[i] = 0;
}

static int hecdsa320_vli_iszero(const uint64_t * vli)
{
    uint64_t aggregate = 0;
    size_t i;

    for(i = 0; i < HECDSA320_NUM_DIGITS; i++)
    {
        aggregate |= vli[i];
    }
    return (int)hconstant_time_is_zero_u64(aggregate);
}

static uint64_t hecdsa320_vli_testbit(const uint64_t * vli, unsigned int bit)
{
    return (vli[bit / 64] & ((uint64_t)1 << (bit % 64)));
}

static unsigned int hecdsa320_vli_numdigits(const uint64_t * vli)
{
    int i;

    for(i = HECDSA320_NUM_DIGITS - 1; i >= 0 && vli[i] == 0; --i);
    return (i + 1);
}

static unsigned int hecdsa320_vli_numbits(const uint64_t * vli)
{
    uint64_t digit;
    unsigned int i;
    unsigned int n = hecdsa320_vli_numdigits(vli);

    if(n == 0)
        return 0;
    digit = vli[n - 1];
    for(i = 0; digit; i++)
        digit >>= 1;
    return ((n - 1) * 64 + i);
}

static void hecdsa320_vli_set(uint64_t * dst, const uint64_t * src)
{
    size_t i;

    for(i = 0; i < HECDSA320_NUM_DIGITS; i++)
        dst[i] = src[i];
}

static int hecdsa320_vli_cmp(const uint64_t * left,const uint64_t * right)
{
    uint64_t borrow = 0;
    uint64_t aggregate = 0;
    uint64_t word = 0;
    size_t i;

    for(i = 0; i < HECDSA320_NUM_DIGITS; i++)
    {
        aggregate |= (left[i] ^ right[i]);
        borrow = hct_sub_word(left[i], right[i], borrow, &word);
    }
    uint64_t is_equal = hconstant_time_is_zero_u64(aggregate);
    int64_t sign = (int64_t)1 - (int64_t)(borrow << 1);
    return (int)(sign * (int64_t)(is_equal ^ 1u));
}

static uint64_t hecdsa320_vli_lshift(uint64_t * result,const uint64_t * in, unsigned int shift)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA320_NUM_DIGITS; i++)
    {
        uint64_t temp = in[i];
        result[i] = (temp << shift) | carry;
        carry = temp >> (64 - shift);
    }
    return carry;
}

static void hecdsa320_vli_rshift1(uint64_t * vli)
{
    uint64_t * end = vli;
    uint64_t carry = 0;

    vli += HECDSA320_NUM_DIGITS;
    while(vli-- > end)
    {
        uint64_t temp = *vli;
        *vli = (temp >> 1) | carry;
        carry = temp << 63;
    }
}

static uint64_t hecdsa320_vli_add(uint64_t * result, const uint64_t * left,const uint64_t * right)
{
    uint64_t carry = 0;
    size_t i;

    for(i = 0; i < HECDSA320_NUM_DIGITS; i++)
    {
        carry = hct_add_word(left[i], right[i], carry, &result[i]);
    }
    return carry;
}

static uint64_t hecdsa320_vli_sub(uint64_t * result, const uint64_t * left, const uint64_t * right)
{
    uint64_t borrow = 0;
    size_t i;

    for(i = 0; i < HECDSA320_NUM_DIGITS; i++)
    {
        borrow = hct_sub_word(left[i], right[i], borrow, &result[i]);
    }
    return borrow;
}

static struct hecdsa320_uint128_t hecdsa320_mul_64_64(uint64_t left, uint64_t right)
{
    struct hecdsa320_uint128_t result;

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

static struct hecdsa320_uint128_t hecdsa320_add_128_128(struct hecdsa320_uint128_t a, struct hecdsa320_uint128_t b)
{
    struct hecdsa320_uint128_t result;
    result.m_low = a.m_low + b.m_low;
    result.m_high = a.m_high + b.m_high + (result.m_low < a.m_low);
    return result;
}

static void hecdsa320_vli_mult(uint64_t * result,const uint64_t * left, const uint64_t * right)
{
    struct hecdsa320_uint128_t r01 = { 0, 0 };
    uint64_t r2 = 0;
    unsigned int i, k;

    for(k = 0; k < HECDSA320_NUM_DIGITS * 2 - 1; ++k)
    {
        unsigned int min = (k < HECDSA320_NUM_DIGITS ? 0 : (k + 1) - HECDSA320_NUM_DIGITS);
        for(i = min; i <= k && i < HECDSA320_NUM_DIGITS; i++)
        {
            struct hecdsa320_uint128_t product = hecdsa320_mul_64_64(left[i], right[k - i]);
            r01 = hecdsa320_add_128_128(r01, product);
            r2 += (r01.m_high < product.m_high);
        }
        result[k] = r01.m_low;
        r01.m_low = r01.m_high;
        r01.m_high = r2;
        r2 = 0;
    }
    result[HECDSA320_NUM_DIGITS * 2 - 1] = r01.m_low;
}

static void hecdsa320_vli_modadd(uint64_t * result, const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t sum[HECDSA320_NUM_DIGITS];
    uint64_t difference[HECDSA320_NUM_DIGITS];
    uint64_t carry = hct_mp_add(sum, left, right, HECDSA320_NUM_DIGITS);
    uint64_t borrow = hct_mp_sub(difference, sum, mod, HECDSA320_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64((uint64_t)((carry != 0) || (borrow == 0)));
    hct_mp_select(result, mask, difference, sum, HECDSA320_NUM_DIGITS);
    hsecure_zero(sum, sizeof(sum));
    hsecure_zero(difference, sizeof(difference));
}

static void hecdsa320_vli_modsub(uint64_t * result,const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t difference[HECDSA320_NUM_DIGITS];
    uint64_t added[HECDSA320_NUM_DIGITS];
    uint64_t borrow = hct_mp_sub(difference, left, right, HECDSA320_NUM_DIGITS);
    hct_mp_add(added, difference, mod, HECDSA320_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64(borrow);
    hct_mp_select(result, mask, added, difference, HECDSA320_NUM_DIGITS);
    hsecure_zero(difference, sizeof(difference));
    hsecure_zero(added, sizeof(added));
}

static void hecdsa320_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod);

static void hecdsa320_vli_modMult_fast(const hecdsa320_curve_t *curve,uint64_t * result,const uint64_t * left,const uint64_t * right)
{
    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    hecdsa320_vli_modmult(result,left,right,curve->p);
}

static void hecdsa320_vli_modSquare_fast(const hecdsa320_curve_t *curve,uint64_t * result,const uint64_t * left)
{
    hecdsa320_vli_modMult_fast(curve,result,left,left);
}

static void hecdsa320_vli_modinv(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
    uint64_t a[HECDSA320_NUM_DIGITS], b[HECDSA320_NUM_DIGITS], u[HECDSA320_NUM_DIGITS], v[HECDSA320_NUM_DIGITS];
    uint64_t carry;
    int cmpresult;

    if(hecdsa320_vli_iszero(input))
    {
        hecdsa320_vli_clear(result);
        return;
    }
    hecdsa320_vli_set(a, input);
    hecdsa320_vli_set(b, mod);
    hecdsa320_vli_clear(u);
    u[0] = 1;
    hecdsa320_vli_clear(v);

    while((cmpresult = hecdsa320_vli_cmp(a, b)) != 0)
    {
        carry = 0;
        if(!(a[0] & 1))
        {
            hecdsa320_vli_rshift1(a);
            if(u[0] & 1)
                carry = hecdsa320_vli_add(u, u, mod);
            hecdsa320_vli_rshift1(u);
            if(carry)
                u[HECDSA320_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(!(b[0] & 1))
        {
            hecdsa320_vli_rshift1(b);
            if(v[0] & 1)
                carry = hecdsa320_vli_add(v, v, mod);
            hecdsa320_vli_rshift1(v);
            if(carry)
                v[HECDSA320_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(cmpresult > 0)
        {
            hecdsa320_vli_sub(a, a, b);
            hecdsa320_vli_rshift1(a);
            if(hecdsa320_vli_cmp(u, v) < 0)
                hecdsa320_vli_add(u, u, mod);
            hecdsa320_vli_sub(u, u, v);
            if(u[0] & 1)
                carry = hecdsa320_vli_add(u, u, mod);
            hecdsa320_vli_rshift1(u);
            if(carry)
                u[HECDSA320_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else
        {
            hecdsa320_vli_sub(b, b, a);
            hecdsa320_vli_rshift1(b);
            if(hecdsa320_vli_cmp(v, u) < 0)
                hecdsa320_vli_add(v, v, mod);
            hecdsa320_vli_sub(v, v, u);
            if(v[0] & 1)
                carry = hecdsa320_vli_add(v, v, mod);
            hecdsa320_vli_rshift1(v);
            if(carry)
                v[HECDSA320_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
    }
    hecdsa320_vli_set(result, u);
}

static void hecdsa320_vli_modmult_secret(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modmul(result,left,right,mod,HECDSA320_NUM_DIGITS);
#else
    hecdsa320_vli_modmult(result,left,right,mod);
#endif
}

static void hecdsa320_vli_modinv_secret(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
#if HECDSA_CONSTANT_TIME
    hct_ecc_modinv(result,input,mod,HECDSA320_NUM_DIGITS);
#else
    hecdsa320_vli_modinv(result,input,mod);
#endif
}

static int hecdsa320_eccpoint_iszero(struct hecdsa320_point_t * point)
{
    return (hecdsa320_vli_iszero(point->x) && hecdsa320_vli_iszero(point->y));
}

static void hecdsa320_eccpoint_double_jacobian(const hecdsa320_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z1)
{
    uint64_t a[HECDSA320_NUM_DIGITS];
    uint64_t A[HECDSA320_NUM_DIGITS];
    uint64_t B[HECDSA320_NUM_DIGITS];
    uint64_t C[HECDSA320_NUM_DIGITS];
    uint64_t D[HECDSA320_NUM_DIGITS];
    uint64_t E[HECDSA320_NUM_DIGITS];
    uint64_t F[HECDSA320_NUM_DIGITS];
    uint64_t tmp[HECDSA320_NUM_DIGITS];
    uint64_t tmp2[HECDSA320_NUM_DIGITS];
    uint64_t X3[HECDSA320_NUM_DIGITS];
    uint64_t Y3[HECDSA320_NUM_DIGITS];
    uint64_t Z3[HECDSA320_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    if(hecdsa320_vli_iszero(z1) || hecdsa320_vli_iszero(y1))
    {
        return;
    }

    if(hecdsa320_vli_iszero(curve->a_inv))
    {
        hecdsa320_vli_clear(a);
    }
    else
    {
        hecdsa320_vli_sub(a,curve->p,curve->a_inv);
    }

    hecdsa320_vli_modSquare_fast(curve,A,x1);
    hecdsa320_vli_modSquare_fast(curve,B,y1);
    hecdsa320_vli_modSquare_fast(curve,C,B);

    hecdsa320_vli_modadd(tmp,x1,B,curve->p);
    hecdsa320_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa320_vli_modsub(tmp,tmp,A,curve->p);
    hecdsa320_vli_modsub(tmp,tmp,C,curve->p);
    hecdsa320_vli_modadd(D,tmp,tmp,curve->p);

    hecdsa320_vli_modSquare_fast(curve,tmp,z1);
    hecdsa320_vli_modSquare_fast(curve,tmp,tmp);
    hecdsa320_vli_modMult_fast(curve,tmp,a,tmp);
    hecdsa320_vli_modadd(E,A,A,curve->p);
    hecdsa320_vli_modadd(E,E,A,curve->p);
    hecdsa320_vli_modadd(E,E,tmp,curve->p);
    hecdsa320_vli_modSquare_fast(curve,F,E);

    hecdsa320_vli_modadd(tmp,D,D,curve->p);
    hecdsa320_vli_modsub(X3,F,tmp,curve->p);

    hecdsa320_vli_modsub(tmp,D,X3,curve->p);
    hecdsa320_vli_modMult_fast(curve,tmp,E,tmp);
    hecdsa320_vli_modadd(tmp2,C,C,curve->p);
    hecdsa320_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa320_vli_modadd(tmp2,tmp2,tmp2,curve->p);
    hecdsa320_vli_modsub(Y3,tmp,tmp2,curve->p);

    hecdsa320_vli_modMult_fast(curve,tmp,y1,z1);
    hecdsa320_vli_modadd(Z3,tmp,tmp,curve->p);

    hecdsa320_vli_set(x1,X3);
    hecdsa320_vli_set(y1,Y3);
    hecdsa320_vli_set(z1,Z3);
}

static void hecdsa320_apply_z(const hecdsa320_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z)
{
    uint64_t t1[HECDSA320_NUM_DIGITS];

    hecdsa320_vli_modSquare_fast(curve,t1, z);
    hecdsa320_vli_modMult_fast(curve,x1, x1, t1);
    hecdsa320_vli_modMult_fast(curve,t1, t1, z);
    hecdsa320_vli_modMult_fast(curve,y1, y1, t1);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa320_xycz_initial_double(const hecdsa320_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2, uint64_t * initialz)
{
    uint64_t z[HECDSA320_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }

    hecdsa320_vli_set(x2, x1);
    hecdsa320_vli_set(y2, y1);
    hecdsa320_vli_clear(z);
    z[0] = 1;
    if(initialz)
        hecdsa320_vli_set(z, initialz);
    hecdsa320_apply_z(curve,x1, y1, z);
    hecdsa320_eccpoint_double_jacobian(curve,x1, y1, z);
    hecdsa320_apply_z(curve,x2, y2, z);
}
#endif


static void hecdsa320_xycz_add(const hecdsa320_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA320_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }

    hecdsa320_vli_modsub(t5, x2, x1, curve->p);
    hecdsa320_vli_modSquare_fast(curve,t5, t5);
    hecdsa320_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa320_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa320_vli_modsub(y2, y2, y1, curve->p);
    hecdsa320_vli_modSquare_fast(curve,t5, y2);
    hecdsa320_vli_modsub(t5, t5, x1, curve->p);
    hecdsa320_vli_modsub(t5, t5, x2, curve->p);
    hecdsa320_vli_modsub(x2, x2, x1, curve->p);
    hecdsa320_vli_modMult_fast(curve,y1, y1, x2);
    hecdsa320_vli_modsub(x2, x1, t5, curve->p);
    hecdsa320_vli_modMult_fast(curve,y2, y2, x2);
    hecdsa320_vli_modsub(y2, y2, y1, curve->p);
    hecdsa320_vli_set(x2, t5);
}

#if !HECDSA_CONSTANT_TIME
static void hecdsa320_xycz_addc(const hecdsa320_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HECDSA320_NUM_DIGITS];
    uint64_t t6[HECDSA320_NUM_DIGITS];
    uint64_t t7[HECDSA320_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }

    hecdsa320_vli_modsub(t5, x2, x1, curve->p);
    hecdsa320_vli_modSquare_fast(curve,t5, t5);
    hecdsa320_vli_modMult_fast(curve,x1, x1, t5);
    hecdsa320_vli_modMult_fast(curve,x2, x2, t5);
    hecdsa320_vli_modadd(t5, y2, y1, curve->p);
    hecdsa320_vli_modsub(y2, y2, y1, curve->p);
    hecdsa320_vli_modsub(t6, x2, x1, curve->p);
    hecdsa320_vli_modMult_fast(curve,y1, y1, t6);
    hecdsa320_vli_modadd(t6, x1, x2, curve->p);
    hecdsa320_vli_modSquare_fast(curve,x2, y2);
    hecdsa320_vli_modsub(x2, x2, t6, curve->p);
    hecdsa320_vli_modsub(t7, x1, x2, curve->p);
    hecdsa320_vli_modMult_fast(curve,y2, y2, t7);
    hecdsa320_vli_modsub(y2, y2, y1, curve->p);
    hecdsa320_vli_modSquare_fast(curve,t7, t5);
    hecdsa320_vli_modsub(t7, t7, t6, curve->p);
    hecdsa320_vli_modsub(t6, t7, x1, curve->p);
    hecdsa320_vli_modMult_fast(curve,t6, t6, t5);
    hecdsa320_vli_modsub(y1, t6, y1, curve->p);
    hecdsa320_vli_set(x1, t7);
}
#endif


static void hecdsa320_eccpoint_mult(const hecdsa320_curve_t *curve,struct hecdsa320_point_t * result, struct hecdsa320_point_t * point, uint64_t * scalar, uint64_t * initialz)
{
    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
#if HECDSA_CONSTANT_TIME
    (void)hct_ecc_scalar_mul(curve->p,curve->a_inv,HECDSA320_NUM_DIGITS,HECDSA320_BYTES*8,point->x,point->y,scalar,initialz,result->x,result->y);
#else

    if(hecdsa320_vli_iszero(scalar))
    {
        hecdsa320_vli_clear(result->x);
        hecdsa320_vli_clear(result->y);
        return;
    }
    if((hecdsa320_vli_numbits(scalar)==1) && (scalar[0]==1))
    {
        hecdsa320_vli_set(result->x,point->x);
        hecdsa320_vli_set(result->y,point->y);
        return;
    }

    uint64_t Rx[2][HECDSA320_NUM_DIGITS];
    uint64_t Ry[2][HECDSA320_NUM_DIGITS];
    uint64_t z[HECDSA320_NUM_DIGITS];
    int i, nb;

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }

    hecdsa320_vli_set(Rx[1], point->x);
    hecdsa320_vli_set(Ry[1], point->y);
    hecdsa320_xycz_initial_double(curve,Rx[1], Ry[1], Rx[0], Ry[0], initialz);
    for(i = hecdsa320_vli_numbits(scalar) - 2; i > 0; --i)
    {
        nb = !hecdsa320_vli_testbit(scalar, i);
        hecdsa320_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
        hecdsa320_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    }
    nb = !hecdsa320_vli_testbit(scalar, 0);
    hecdsa320_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
    hecdsa320_vli_modsub(z, Rx[1], Rx[0], curve->p);
    hecdsa320_vli_modMult_fast(curve,z, z, Ry[1 - nb]);
    hecdsa320_vli_modMult_fast(curve,z, z, point->x);
    hecdsa320_vli_modinv(z, z, curve->p);
    hecdsa320_vli_modMult_fast(curve,z, z, point->y);
    hecdsa320_vli_modMult_fast(curve,z, z, Rx[1 - nb]);
    hecdsa320_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    hecdsa320_apply_z(curve,Rx[0], Ry[0], z);
    hecdsa320_vli_set(result->x, Rx[0]);
    hecdsa320_vli_set(result->y, Ry[0]);

#endif
}

static void hecdsa320_ecc_bytes2native(uint64_t * native, const uint8_t * bytes)
{
    memset(native,0,sizeof(uint64_t)*HECDSA320_NUM_DIGITS);
    for(size_t i=0; i < HECDSA320_BYTES; i++)
    {
        native[i/8] |= ((uint64_t)bytes[HECDSA320_BYTES-1-i]) << ((i%8)*8);
    }
}

static void hecdsa320_ecc_native2bytes(uint8_t * bytes, const uint64_t * native)
{
    for(size_t i=0; i < HECDSA320_BYTES; i++)
    {
        bytes[HECDSA320_BYTES-1-i] = (uint8_t)(native[i/8] >> ((i%8)*8));
    }
}

static void hecdsa320_ecc_hash2native(const hecdsa320_curve_t *curve,uint64_t * native,const uint8_t * hash)
{
    unsigned int nbits;
    hecdsa320_ecc_bytes2native(native,hash);
    nbits=hecdsa320_vli_numbits(curve->n);
    if(nbits < HECDSA320_BYTES*8)
    {
        unsigned int shift=HECDSA320_BYTES*8-nbits;
        while(shift--)
        {
            hecdsa320_vli_rshift1(native);
        }
    }
}

static void hecdsa320_vli_modpow(const hecdsa320_curve_t *curve,uint64_t * result,const uint64_t * base,const uint64_t * exponent,const uint64_t * modulus)
{
    uint64_t tmp[HECDSA320_NUM_DIGITS];
    (void)modulus;
    int bits = (int)hecdsa320_vli_numbits(exponent);
    hecdsa320_vli_clear(result);
    result[0] = 1;
    for(int i = bits - 1; i >= 0; --i)
    {
        hecdsa320_vli_modSquare_fast(curve,tmp,result);
        hecdsa320_vli_set(result,tmp);
        if(hecdsa320_vli_testbit(exponent,i))
        {
            hecdsa320_vli_modMult_fast(curve,tmp,result,base);
            hecdsa320_vli_set(result,tmp);
        }
    }
}

static void hecdsa320_mod_sqrt(const hecdsa320_curve_t *curve,uint64_t * a)
{
    uint64_t p_minus_1[HECDSA320_NUM_DIGITS];
    uint64_t q[HECDSA320_NUM_DIGITS];
    uint64_t z[HECDSA320_NUM_DIGITS];
    uint64_t c[HECDSA320_NUM_DIGITS];
    uint64_t t[HECDSA320_NUM_DIGITS];
    uint64_t r[HECDSA320_NUM_DIGITS];
    uint64_t tmp[HECDSA320_NUM_DIGITS];
    uint64_t exp[HECDSA320_NUM_DIGITS];
    uint64_t one[HECDSA320_NUM_DIGITS];
    uint64_t zero[HECDSA320_NUM_DIGITS];
    uint64_t minus_one[HECDSA320_NUM_DIGITS];
    size_t s;
    size_t m;
    uint32_t base;

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    hecdsa320_vli_clear(one);
    one[0] = 1;
    hecdsa320_vli_clear(zero);
    hecdsa320_vli_sub(p_minus_1,curve->p,one);
    if((curve->p[0] & 3) == 3)
    {
        uint64_t carry = hecdsa320_vli_add(exp,curve->p,one);
        hecdsa320_vli_rshift1(exp);
        if(carry)
            exp[HECDSA320_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        hecdsa320_vli_rshift1(exp);
        hecdsa320_vli_modpow(curve,tmp,a,exp,curve->p);
        hecdsa320_vli_set(a,tmp);
        return;
    }
    s = 0;
    hecdsa320_vli_set(q,p_minus_1);
    while(!hecdsa320_vli_testbit(q,0))
    {
        hecdsa320_vli_rshift1(q);
        s++;
    }
    hecdsa320_vli_sub(minus_one,curve->p,one);
    hecdsa320_vli_set(exp,p_minus_1);
    hecdsa320_vli_rshift1(exp);
    for(base = 2; base < 0xFFFFFFFFu; base++)
    {
        hecdsa320_vli_clear(z);
        z[0] = base;
        hecdsa320_vli_modpow(curve,tmp,z,exp,curve->p);
        if(hecdsa320_vli_cmp(tmp,minus_one) == 0)
        {
            break;
        }
    }
    if(base == 0xFFFFFFFFu)
    {
        hecdsa320_vli_clear(a);
        return;
    }
    m = s;
    hecdsa320_vli_modpow(curve,c,z,q,curve->p);
    hecdsa320_vli_modpow(curve,t,a,q,curve->p);
    hecdsa320_vli_add(exp,q,one);
    hecdsa320_vli_rshift1(exp);
    hecdsa320_vli_modpow(curve,r,a,exp,curve->p);
    size_t outer_iterations = 0;
    while(hecdsa320_vli_cmp(t,one) != 0)
    {
        if(++outer_iterations > 256)
        {
            hecdsa320_vli_clear(a);
            return;
        }
        size_t i = 1;
        hecdsa320_vli_modSquare_fast(curve,tmp,t);
        while((i < m) && (hecdsa320_vli_cmp(tmp,one) != 0))
        {
            hecdsa320_vli_modSquare_fast(curve,tmp,tmp);
            i++;
        }
        if(i >= m)
        {
            hecdsa320_vli_clear(a);
            return;
        }
        hecdsa320_vli_set(exp,one);
        for(size_t j = 0; j < (m - i - 1); j++)
        {
            hecdsa320_vli_lshift(exp,exp,1);
        }
        hecdsa320_vli_modpow(curve,z,c,exp,curve->p);
        hecdsa320_vli_modSquare_fast(curve,c,z);
        hecdsa320_vli_modMult_fast(curve,tmp,t,c);
        hecdsa320_vli_set(t,tmp);
        hecdsa320_vli_modMult_fast(curve,tmp,r,z);
        hecdsa320_vli_set(r,tmp);
        m = i;
    }
    hecdsa320_vli_set(a,r);
}

static int hecdsa320_ecc_point_decompress(const hecdsa320_curve_t *curve,struct hecdsa320_point_t * point, const uint8_t * compressed)
{
    uint64_t rhs[HECDSA320_NUM_DIGITS];
    uint64_t check[HECDSA320_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    if((point==NULL) || (compressed==NULL))
    {
        return 0;
    }
    if((compressed[0]!=0x02) && (compressed[0]!=0x03))
    {
        return 0;
    }
    hecdsa320_ecc_bytes2native(point->x, compressed + 1);
    if(hecdsa320_vli_cmp(curve->p, point->x) != 1)
    {
        return 0;
    }
    hecdsa320_vli_modSquare_fast(curve,point->y, point->x);
    hecdsa320_vli_modsub(point->y, point->y, curve->a_inv, curve->p);
    hecdsa320_vli_modMult_fast(curve,point->y, point->y, point->x);
    hecdsa320_vli_modadd(point->y, point->y, curve->b, curve->p);
    memcpy(rhs,point->y,sizeof(rhs));
    hecdsa320_mod_sqrt(curve,point->y);
    hecdsa320_vli_modSquare_fast(curve,check,point->y);
    if(hecdsa320_vli_cmp(check,rhs) != 0)
    {
        return 0;
    }
    if((point->y[0] & 0x01) != (compressed[0] & 0x01))
        hecdsa320_vli_sub(point->y, curve->p, point->y);
    return 1;
}

static void hecdsa320_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
    uint64_t product[2 * HECDSA320_NUM_DIGITS];
    uint64_t modmultiple[2 * HECDSA320_NUM_DIGITS];
    unsigned int digitshift, bitshift;
    unsigned int productbits;
    unsigned int modbits = hecdsa320_vli_numbits(mod);

    hecdsa320_vli_mult(product, left, right);
    productbits = hecdsa320_vli_numbits(product + HECDSA320_NUM_DIGITS);
    if(productbits)
        productbits += HECDSA320_NUM_DIGITS * 64;
    else
        productbits = hecdsa320_vli_numbits(product);
    if(productbits < modbits)
    {
        hecdsa320_vli_set(result, product);
        return;
    }
    hecdsa320_vli_clear(modmultiple);
    hecdsa320_vli_clear(modmultiple + HECDSA320_NUM_DIGITS);
    digitshift = (productbits - modbits) / 64;
    bitshift = (productbits - modbits) % 64;
    if(bitshift)
        modmultiple[digitshift + HECDSA320_NUM_DIGITS] = hecdsa320_vli_lshift(modmultiple + digitshift, mod, bitshift);
    else
        hecdsa320_vli_set(modmultiple + digitshift, mod);
    hecdsa320_vli_clear(result);
    result[0] = 1;
    while(productbits > HECDSA320_NUM_DIGITS * 64 || hecdsa320_vli_cmp(modmultiple, mod) >= 0)
    {
        int l_cmp = hecdsa320_vli_cmp(modmultiple + HECDSA320_NUM_DIGITS, product + HECDSA320_NUM_DIGITS);
        if(l_cmp < 0 || (l_cmp == 0 && hecdsa320_vli_cmp(modmultiple, product) <= 0))
        {
            if(hecdsa320_vli_sub(product, product, modmultiple))
                hecdsa320_vli_sub(product + HECDSA320_NUM_DIGITS, product + HECDSA320_NUM_DIGITS, result);
            hecdsa320_vli_sub(product + HECDSA320_NUM_DIGITS, product + HECDSA320_NUM_DIGITS, modmultiple + HECDSA320_NUM_DIGITS);
        }
        uint64_t carry = (modmultiple[HECDSA320_NUM_DIGITS] & 0x01) << 63;
        hecdsa320_vli_rshift1(modmultiple + HECDSA320_NUM_DIGITS);
        hecdsa320_vli_rshift1(modmultiple);
        modmultiple[HECDSA320_NUM_DIGITS - 1] |= carry;
        --productbits;
    }
    hecdsa320_vli_set(result, product);
}

static unsigned int hecdsa320_umax(unsigned int a, unsigned int b)
{
    return (a > b ? a : b);
}

int hecdsa320_ecdh256_keygen(const hecdsa320_curve_t *curve,const hecdsa320_public_key_t public_key, const hecdsa320_private_key_t private_key, hecdsa320_shared_key_t shared_key)
{
    struct hecdsa320_point_t lpublic;
    struct hecdsa320_point_t product;
    uint64_t lprivate[HECDSA320_NUM_DIGITS];
    uint64_t lrandom[HECDSA320_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    if(!hecdsa320_get_random_number(lrandom))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA320_SHARED_KEY_SIZE);
        return 0;
    }
    if(!hecdsa320_ecc_point_decompress(curve,&lpublic, public_key))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA320_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa320_ecc_bytes2native(lprivate, private_key);
    if(hecdsa320_vli_iszero(lprivate) || (hecdsa320_vli_cmp(curve->n, lprivate) != 1))
    {
        hsecure_zero(lrandom,sizeof(lrandom));
        hsecure_zero(lprivate,sizeof(lprivate));
        hsecure_zero(shared_key,HECDSA320_SHARED_KEY_SIZE);
        return 0;
    }
    hecdsa320_eccpoint_mult(curve,&product, &lpublic, lprivate, lrandom);
    hecdsa320_ecc_native2bytes(shared_key, product.x);
    bool ok=!hecdsa320_eccpoint_iszero(&product);
    if(!ok)
    {
        hsecure_zero(shared_key,HECDSA320_SHARED_KEY_SIZE);
    }
    hsecure_zero(lrandom,sizeof(lrandom));
    hsecure_zero(lprivate,sizeof(lprivate));
    return ok;
}


int hecdsa320_public_key_from_private(const hecdsa320_curve_t *curve,hecdsa320_public_key_t public_key,const hecdsa320_private_key_t private_key)
{
    uint64_t lprivate[HECDSA320_NUM_DIGITS];
    struct hecdsa320_point_t lpublic;
    struct hecdsa320_point_t curve_g;

    if((public_key == NULL) || (private_key == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    hecdsa320_ecc_bytes2native(lprivate,private_key);
    if(hecdsa320_vli_iszero(lprivate) || (hecdsa320_vli_cmp(curve->n,lprivate) != 1))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));
    hecdsa320_eccpoint_mult(curve,&lpublic,&curve_g,lprivate,NULL);
    if(hecdsa320_eccpoint_iszero(&lpublic))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    hecdsa320_ecc_native2bytes(public_key + 1,lpublic.x);
    public_key[0] = 2 + (lpublic.y[0] & 0x01);
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa320_keygen(const hecdsa320_curve_t *curve,hecdsa320_public_key_t public_key, hecdsa320_private_key_t private_key)
{
    uint64_t lprivate[HECDSA320_NUM_DIGITS];
    int retry = 0;

    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    do
    {
        if(!hecdsa320_get_random_number(lprivate) || (retry++ >= HECDSA320_MAX_RETRY))
        {
            hsecure_zero(lprivate,sizeof(lprivate));
            hsecure_zero(private_key,HECDSA320_PRIVATE_KEY_SIZE);
            hsecure_zero(public_key,HECDSA320_PUBLIC_KEY_SIZE);
            return 0;
        }
        hecdsa320_ecc_native2bytes(private_key,lprivate);
    }
    while(!hecdsa320_public_key_from_private(curve,public_key,private_key));
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hecdsa320_public_key_decompress(const hecdsa320_curve_t *curve,const hecdsa320_public_key_t public_key,hecdsa320_public_decompress_key_t public_key_decompress)
{
    struct hecdsa320_point_t lpublic;
    if(public_key_decompress==NULL)
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    if(!hecdsa320_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa320_ecc_native2bytes(public_key_decompress, lpublic.x);
    hecdsa320_ecc_native2bytes(public_key_decompress+HECDSA320_BYTES, lpublic.y);

    return 1;
}

int hecdsa320_sign(const hecdsa320_curve_t *curve,const hecdsa320_private_key_t private_key, const hecdsa320_hash_t hash256, hecdsa320_signature_t signature)
{
    uint64_t k[HECDSA320_NUM_DIGITS];
    uint64_t tmp[HECDSA320_NUM_DIGITS];
    uint64_t s[HECDSA320_NUM_DIGITS];
    struct hecdsa320_point_t p;
    int retry = 0;
    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    struct hecdsa320_point_t curve_g;
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));

    hecdsa320_ecc_bytes2native(tmp, private_key);
    if(hecdsa320_vli_iszero(tmp) || (hecdsa320_vli_cmp(curve->n, tmp) != 1))
    {
        hsecure_zero(signature,HECDSA320_SIGNATURE_SIZE);
        hsecure_zero(tmp,sizeof(tmp));
        return 0;
    }

    for(;;)
    {
        if(!hecdsa320_get_random_number(k) || (retry++ >= HECDSA320_MAX_RETRY))
        {
            hsecure_zero(k,sizeof(k));
            hsecure_zero(signature,HECDSA320_SIGNATURE_SIZE);
            return 0;
        }
        if(hecdsa320_vli_iszero(k) || (hecdsa320_vli_cmp(curve->n, k) != 1))
        {
            continue;
        }
        hecdsa320_eccpoint_mult(curve,&p, &curve_g, k, NULL);
        while(hecdsa320_vli_cmp(curve->n, p.x) != 1)
            hecdsa320_vli_sub(p.x, p.x, curve->n);
        if(hecdsa320_vli_iszero(p.x))
        {
            continue;
        }
        hecdsa320_ecc_bytes2native(tmp, private_key);
        hecdsa320_vli_modmult_secret(s, p.x, tmp, curve->n);
        hecdsa320_ecc_hash2native(curve,tmp,hash256);
        hecdsa320_vli_modadd(s, tmp, s, curve->n);
        hecdsa320_vli_modinv_secret(k, k, curve->n);
        hecdsa320_vli_modmult_secret(s, s, k, curve->n);
        if(hecdsa320_vli_iszero(s))
        {
            continue;
        }
        break;
    }
    hecdsa320_ecc_native2bytes(signature, p.x);
    hecdsa320_ecc_native2bytes(signature + HECDSA320_BYTES, s);
    hsecure_zero(k,sizeof(k));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(&p,sizeof(p));

    return 1;
}

int hecdsa320_verify(const hecdsa320_curve_t *curve,const hecdsa320_public_key_t public_key, const hecdsa320_hash_t hash256, const hecdsa320_signature_t signature)
{
    uint64_t u1[HECDSA320_NUM_DIGITS], u2[HECDSA320_NUM_DIGITS];
    uint64_t z[HECDSA320_NUM_DIGITS];
    struct hecdsa320_point_t lpublic, sum;
    uint64_t rx[HECDSA320_NUM_DIGITS];
    uint64_t ry[HECDSA320_NUM_DIGITS];
    uint64_t tx[HECDSA320_NUM_DIGITS];
    uint64_t ty[HECDSA320_NUM_DIGITS];
    uint64_t tz[HECDSA320_NUM_DIGITS];
    uint64_t r[HECDSA320_NUM_DIGITS], s[HECDSA320_NUM_DIGITS];
    int i;
    if(curve==NULL)
    {
        curve=&hecdsa320_curve_brainpoolP320r1;
    }
    struct hecdsa320_point_t curve_g;
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));



    if(!hecdsa320_ecc_point_decompress(curve,&lpublic, public_key))
    {
        return 0;
    }
    hecdsa320_ecc_bytes2native(r, signature);
    hecdsa320_ecc_bytes2native(s, signature + HECDSA320_BYTES);
    if(hecdsa320_vli_iszero(r) || hecdsa320_vli_iszero(s))
        return 0;
    if(hecdsa320_vli_cmp(curve->n, r) != 1 || hecdsa320_vli_cmp(curve->n, s) != 1)
        return 0;
    hecdsa320_vli_modinv(z, s, curve->n);
    hecdsa320_ecc_hash2native(curve,u1,hash256);
    hecdsa320_vli_modmult(u1, u1, z, curve->n);
    hecdsa320_vli_modmult(u2, r, z, curve->n);
    hecdsa320_vli_set(sum.x, lpublic.x);
    hecdsa320_vli_set(sum.y, lpublic.y);
    hecdsa320_vli_set(tx, curve_g.x);
    hecdsa320_vli_set(ty, curve_g.y);
    hecdsa320_vli_modsub(z, sum.x, tx, curve->p);
    hecdsa320_xycz_add(curve,tx, ty, sum.x, sum.y);
    hecdsa320_vli_modinv(z, z, curve->p);
    hecdsa320_apply_z(curve,sum.x, sum.y, z);
    struct hecdsa320_point_t * points[4] = { NULL, &curve_g, &lpublic, &sum };
    unsigned int numbits = hecdsa320_umax(hecdsa320_vli_numbits(u1), hecdsa320_vli_numbits(u2));
    struct hecdsa320_point_t * point = points[(!!hecdsa320_vli_testbit(u1, numbits - 1)) | ((!!hecdsa320_vli_testbit(u2, numbits - 1)) << 1)];
    hecdsa320_vli_set(rx, point->x);
    hecdsa320_vli_set(ry, point->y);
    hecdsa320_vli_clear(z);
    z[0] = 1;
    for(i = numbits - 2; i >= 0; --i)
    {
        hecdsa320_eccpoint_double_jacobian(curve,rx, ry, z);
        int index = (!!hecdsa320_vli_testbit(u1, i)) | ((!!hecdsa320_vli_testbit(u2, i)) << 1);
        struct hecdsa320_point_t * point = points[index];
        if(point)
        {
            hecdsa320_vli_set(tx, point->x);
            hecdsa320_vli_set(ty, point->y);
            hecdsa320_apply_z(curve,tx, ty, z);
            hecdsa320_vli_modsub(tz, rx, tx, curve->p);
            hecdsa320_xycz_add(curve,tx, ty, rx, ry);
            hecdsa320_vli_modMult_fast(curve,z, z, tz);
        }
    }
    hecdsa320_vli_modinv(z, z, curve->p);
    hecdsa320_apply_z(curve,rx, ry, z);
    while(hecdsa320_vli_cmp(curve->n, rx) != 1)
        hecdsa320_vli_sub(rx, rx, curve->n);
    return (hecdsa320_vli_cmp(rx, r) == 0);
}
