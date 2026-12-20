/***************************************************************
 * Name:      hsm2.c
 * Purpose:   实现hsm2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsm2.h"
#include "../hsm3.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../hconstanttime_ecc.h"

#define HSM2_NUM_DIGITS        (HSM2_BYTES / sizeof(uint64_t))
#define HSM2_MAX_RETRY         (16)

HDEFAULTS_RO_ATTRIBUTE
const hsm2_curve_t hsm2_curve_sm2=
{
    /*
     * p，低位在前
     */
    {
        0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFF00000000ull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFEFFFFFFFFull
    },
    /*
     * a的相反数
     */
    {
        0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull
    },
    /*
     * b,低位在前
     */
    {
        0xDDBCBD414D940E93ull, 0xF39789F515AB8F92ull, 0x4D5A9E4BCF6509A7ull, 0x28E9FA9E9D9F5E34ull
    },
    /*
     * n,低位在前
     */
    {
        0x53BBF40939D54123ull, 0x7203DF6B21C6052Bull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFEFFFFFFFFull
    },
    /*
     * x,低位在前
     */
    {
        0x715A4589334C74C7ull, 0x8FE30BBFF2660BE1ull, 0x5F9904466A39C994ull, 0x32C4AE2C1F198119ull
    },
    /*
     * y,低位在前
     */
    {
        0x02DF32E52139F0A0ull, 0xD0A9877CC62A4740ull, 0x59BDCEE36B692153ull, 0xBC3736A2F4F6779Cull
    }
};

struct hsm2_uint128_t
{
    uint64_t m_low;
    uint64_t m_high;
};

struct hsm2_point_t
{
    uint64_t x[HSM2_NUM_DIGITS];
    uint64_t y[HSM2_NUM_DIGITS];
};

static void hsm2_ecc_bytes2native(uint64_t * native, const uint8_t * bytes);
static void hsm2_ecc_native2bytes(uint8_t * bytes, const uint64_t * native);
static bool hsm2_ecc_point_decompress(const hsm2_curve_t *curve,struct hsm2_point_t * point, const uint8_t * compressed);
static bool hsm2_ecc_point_is_valid(const hsm2_curve_t *curve,const struct hsm2_point_t * point);

#ifndef HSM2_RAND
#include "hdefaults.h"
#endif // HSM2_RAND

static int hsm2_get_random_number(uint64_t * vli)
{
#ifndef HSM2_RAND
    if(hgetrandom(vli,sizeof(uint64_t) * HSM2_NUM_DIGITS,0) != (hgetrandom_ssize_t)(sizeof(uint64_t) * HSM2_NUM_DIGITS))
    {
        hsecure_zero(vli,sizeof(uint64_t) * HSM2_NUM_DIGITS);
        return 0;
    }
#else
    uint64_t v;
    int i;
    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        v = (uint64_t)(HSM2_RAND() & 0xffff) << 0;
        v |= (uint64_t)(HSM2_RAND() & 0xffff) << 16;
        v |= (uint64_t)(HSM2_RAND() & 0xffff) << 32;
        v |= (uint64_t)(HSM2_RAND() & 0xffff) << 48;
        vli[i] = v;
    }
#endif
    return 1;
}

static void hsm2_vli_clear(uint64_t * vli)
{
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
        vli[i] = 0;
}

static int hsm2_vli_iszero(const uint64_t * vli)
{
    uint64_t aggregate = 0;
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        aggregate |= vli[i];
    }
    return (int)hconstant_time_is_zero_u64(aggregate);
}

static uint64_t hsm2_vli_testbit(uint64_t * vli, unsigned int bit)
{
    return (vli[bit / 64] & ((uint64_t)1 << (bit % 64)));
}

static unsigned int hsm2_vli_numdigits(const uint64_t * vli)
{
    int i;

    for(i = HSM2_NUM_DIGITS - 1; i >= 0 && vli[i] == 0; --i);
    return (i + 1);
}

static unsigned int hsm2_vli_numbits(const uint64_t * vli)
{
    uint64_t digit;
    unsigned int i;
    unsigned int n = hsm2_vli_numdigits(vli);

    if(n == 0)
        return 0;
    digit = vli[n - 1];
    for(i = 0; digit; i++)
        digit >>= 1;
    return ((n - 1) * 64 + i);
}

static void hsm2_vli_set(uint64_t * dst, const uint64_t * src)
{
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
        dst[i] = src[i];
}

static int hsm2_vli_cmp(const uint64_t * left,const uint64_t * right)
{
    uint64_t borrow = 0;
    uint64_t aggregate = 0;
    uint64_t word = 0;
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        aggregate |= (left[i] ^ right[i]);
        borrow = hct_sub_word(left[i], right[i], borrow, &word);
    }
    uint64_t is_equal = hconstant_time_is_zero_u64(aggregate);
    int64_t sign = (int64_t)1 - (int64_t)(borrow << 1);
    return (int)(sign * (int64_t)(is_equal ^ 1u));
}

static uint64_t hsm2_vli_lshift(uint64_t * result,const uint64_t * in, unsigned int shift)
{
    uint64_t carry = 0;
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        uint64_t temp = in[i];
        result[i] = (temp << shift) | carry;
        carry = temp >> (64 - shift);
    }
    return carry;
}

static void hsm2_vli_rshift1(uint64_t * vli)
{
    uint64_t * end = vli;
    uint64_t carry = 0;

    vli += HSM2_NUM_DIGITS;
    while(vli-- > end)
    {
        uint64_t temp = *vli;
        *vli = (temp >> 1) | carry;
        carry = temp << 63;
    }
}

static uint64_t hsm2_vli_add(uint64_t * result, const uint64_t * left,const uint64_t * right)
{
    uint64_t carry = 0;
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        carry = hct_add_word(left[i], right[i], carry, &result[i]);
    }
    return carry;
}

static uint64_t hsm2_vli_sub(uint64_t * result, const uint64_t * left, const uint64_t * right)
{
    uint64_t borrow = 0;
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        borrow = hct_sub_word(left[i], right[i], borrow, &result[i]);
    }
    return borrow;
}

static struct hsm2_uint128_t hsm2_mul_64_64(uint64_t left, uint64_t right)
{
    struct hsm2_uint128_t result;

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

static struct hsm2_uint128_t hsm2_add_128_128(struct hsm2_uint128_t a, struct hsm2_uint128_t b)
{
    struct hsm2_uint128_t result;
    result.m_low = a.m_low + b.m_low;
    result.m_high = a.m_high + b.m_high + (result.m_low < a.m_low);
    return result;
}

static void hsm2_vli_mult(uint64_t * result,const uint64_t * left, const uint64_t * right)
{
    struct hsm2_uint128_t r01 = { 0, 0 };
    uint64_t r2 = 0;
    unsigned int i, k;

    for(k = 0; k < HSM2_NUM_DIGITS * 2 - 1; ++k)
    {
        unsigned int min = (k < HSM2_NUM_DIGITS ? 0 : (k + 1) - HSM2_NUM_DIGITS);
        for(i = min; i <= k && i < HSM2_NUM_DIGITS; i++)
        {
            struct hsm2_uint128_t product = hsm2_mul_64_64(left[i], right[k - i]);
            r01 = hsm2_add_128_128(r01, product);
            r2 += (r01.m_high < product.m_high);
        }
        result[k] = r01.m_low;
        r01.m_low = r01.m_high;
        r01.m_high = r2;
        r2 = 0;
    }
    result[HSM2_NUM_DIGITS * 2 - 1] = r01.m_low;
}

static void hsm2_vli_modadd(uint64_t * result, const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t sum[HSM2_NUM_DIGITS];
    uint64_t difference[HSM2_NUM_DIGITS];
    uint64_t carry = hct_mp_add(sum, left, right, HSM2_NUM_DIGITS);
    uint64_t borrow = hct_mp_sub(difference, sum, mod, HSM2_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64((uint64_t)((carry != 0) || (borrow == 0)));
    hct_mp_select(result, mask, difference, sum, HSM2_NUM_DIGITS);
    hsecure_zero(sum, sizeof(sum));
    hsecure_zero(difference, sizeof(difference));
}

static void hsm2_vli_modsub(uint64_t * result,const uint64_t * left,const uint64_t * right,const uint64_t * mod)
{
    uint64_t difference[HSM2_NUM_DIGITS];
    uint64_t added[HSM2_NUM_DIGITS];
    uint64_t borrow = hct_mp_sub(difference, left, right, HSM2_NUM_DIGITS);
    hct_mp_add(added, difference, mod, HSM2_NUM_DIGITS);
    uint64_t mask = hconstant_time_mask_u64(borrow);
    hct_mp_select(result, mask, added, difference, HSM2_NUM_DIGITS);
    hsecure_zero(difference, sizeof(difference));
    hsecure_zero(added, sizeof(added));
}

static bool hsm2_ecc_point_decode(const hsm2_curve_t *curve,struct hsm2_point_t * point, const uint8_t * public_key)
{
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    if((point==NULL) || (public_key==NULL))
    {
        return false;
    }
    if((public_key[0] == 0x02) || (public_key[0] == 0x03))
    {
        return hsm2_ecc_point_decompress(curve,point,public_key);
    }
    if(public_key[0] != 0x04)
    {
        return false;
    }
    hsm2_ecc_bytes2native(point->x,public_key + 1);
    hsm2_ecc_bytes2native(point->y,public_key + 1 + HSM2_BYTES);
    return hsm2_ecc_point_is_valid(curve,point);
}

static void hsm2_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod);

static void hsm2_vli_modMult_fast(const hsm2_curve_t *curve,uint64_t * result, uint64_t * left, uint64_t * right)
{
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    hsm2_vli_modmult(result,left,right,curve->p);
}

static void hsm2_vli_modSquare_fast(const hsm2_curve_t *curve,uint64_t * result, uint64_t * left)
{
    hsm2_vli_modMult_fast(curve,result,left,left);
}

static void hsm2_vli_modinv(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
    uint64_t a[HSM2_NUM_DIGITS], b[HSM2_NUM_DIGITS], u[HSM2_NUM_DIGITS], v[HSM2_NUM_DIGITS];
    uint64_t carry;
    int cmpresult;

    if(hsm2_vli_iszero(input))
    {
        hsm2_vli_clear(result);
        return;
    }
    hsm2_vli_set(a, input);
    hsm2_vli_set(b, mod);
    hsm2_vli_clear(u);
    u[0] = 1;
    hsm2_vli_clear(v);

    while((cmpresult = hsm2_vli_cmp(a, b)) != 0)
    {
        carry = 0;
        if(!(a[0] & 1))
        {
            hsm2_vli_rshift1(a);
            if(u[0] & 1)
                carry = hsm2_vli_add(u, u, mod);
            hsm2_vli_rshift1(u);
            if(carry)
                u[HSM2_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(!(b[0] & 1))
        {
            hsm2_vli_rshift1(b);
            if(v[0] & 1)
                carry = hsm2_vli_add(v, v, mod);
            hsm2_vli_rshift1(v);
            if(carry)
                v[HSM2_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else if(cmpresult > 0)
        {
            hsm2_vli_sub(a, a, b);
            hsm2_vli_rshift1(a);
            if(hsm2_vli_cmp(u, v) < 0)
                hsm2_vli_add(u, u, mod);
            hsm2_vli_sub(u, u, v);
            if(u[0] & 1)
                carry = hsm2_vli_add(u, u, mod);
            hsm2_vli_rshift1(u);
            if(carry)
                u[HSM2_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
        else
        {
            hsm2_vli_sub(b, b, a);
            hsm2_vli_rshift1(b);
            if(hsm2_vli_cmp(v, u) < 0)
                hsm2_vli_add(v, v, mod);
            hsm2_vli_sub(v, v, u);
            if(v[0] & 1)
                carry = hsm2_vli_add(v, v, mod);
            hsm2_vli_rshift1(v);
            if(carry)
                v[HSM2_NUM_DIGITS - 1] |= 0x8000000000000000ull;
        }
    }
    hsm2_vli_set(result, u);
}

static void hsm2_vli_modmult_secret(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
#if HSM2_CONSTANT_TIME
    hct_ecc_modmul(result,left,right,mod,HSM2_NUM_DIGITS);
#else
    hsm2_vli_modmult(result,left,right,mod);
#endif
}

static void hsm2_vli_modinv_secret(uint64_t * result, const uint64_t * input,const uint64_t * mod)
{
#if HSM2_CONSTANT_TIME
    hct_ecc_modinv(result,input,mod,HSM2_NUM_DIGITS);
#else
    hsm2_vli_modinv(result,input,mod);
#endif
}

static int hsm2_eccpoint_iszero(struct hsm2_point_t * point)
{
    return (hsm2_vli_iszero(point->x) && hsm2_vli_iszero(point->y));
}

static void hsm2_eccpoint_double_jacobian(const hsm2_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z1)
{
    uint64_t t4[HSM2_NUM_DIGITS];
    uint64_t t5[HSM2_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }

    if(hsm2_vli_iszero(z1))
        return;
    hsm2_vli_modSquare_fast(curve,t4, y1);
    hsm2_vli_modMult_fast(curve,t5, x1, t4);
    hsm2_vli_modSquare_fast(curve,t4, t4);
    hsm2_vli_modMult_fast(curve,y1, y1, z1);
    hsm2_vli_modSquare_fast(curve,z1, z1);
    hsm2_vli_modadd(x1, x1, z1, curve->p);
    hsm2_vli_modadd(z1, z1, z1, curve->p);
    hsm2_vli_modsub(z1, x1, z1, curve->p);
    hsm2_vli_modMult_fast(curve,x1, x1, z1);
    hsm2_vli_modadd(z1, x1, x1, curve->p);
    hsm2_vli_modadd(x1, x1, z1, curve->p);
    if(hsm2_vli_testbit(x1, 0))
    {
        uint64_t carry = hsm2_vli_add(x1, x1, curve->p);
        hsm2_vli_rshift1(x1);
        x1[HSM2_NUM_DIGITS - 1] |= carry << 63;
    }
    else
    {
        hsm2_vli_rshift1(x1);
    }
    hsm2_vli_modSquare_fast(curve,z1, x1);
    hsm2_vli_modsub(z1, z1, t5, curve->p);
    hsm2_vli_modsub(z1, z1, t5, curve->p);
    hsm2_vli_modsub(t5, t5, z1, curve->p);
    hsm2_vli_modMult_fast(curve,x1, x1, t5);
    hsm2_vli_modsub(t4, x1, t4, curve->p);
    hsm2_vli_set(x1, z1);
    hsm2_vli_set(z1, y1);
    hsm2_vli_set(y1, t4);
}

static void hsm2_apply_z(const hsm2_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * z)
{
    uint64_t t1[HSM2_NUM_DIGITS];

    hsm2_vli_modSquare_fast(curve,t1, z);
    hsm2_vli_modMult_fast(curve,x1, x1, t1);
    hsm2_vli_modMult_fast(curve,t1, t1, z);
    hsm2_vli_modMult_fast(curve,y1, y1, t1);
}

#if !HSM2_CONSTANT_TIME
static void hsm2_xycz_initial_double(const hsm2_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2, uint64_t * initialz)
{
    uint64_t z[HSM2_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }

    hsm2_vli_set(x2, x1);
    hsm2_vli_set(y2, y1);
    hsm2_vli_clear(z);
    z[0] = 1;
    if(initialz)
        hsm2_vli_set(z, initialz);
    hsm2_apply_z(curve,x1, y1, z);
    hsm2_eccpoint_double_jacobian(curve,x1, y1, z);
    hsm2_apply_z(curve,x2, y2, z);
}
#endif


static void hsm2_xycz_add(const hsm2_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HSM2_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }

    hsm2_vli_modsub(t5, x2, x1, curve->p);
    hsm2_vli_modSquare_fast(curve,t5, t5);
    hsm2_vli_modMult_fast(curve,x1, x1, t5);
    hsm2_vli_modMult_fast(curve,x2, x2, t5);
    hsm2_vli_modsub(y2, y2, y1, curve->p);
    hsm2_vli_modSquare_fast(curve,t5, y2);
    hsm2_vli_modsub(t5, t5, x1, curve->p);
    hsm2_vli_modsub(t5, t5, x2, curve->p);
    hsm2_vli_modsub(x2, x2, x1, curve->p);
    hsm2_vli_modMult_fast(curve,y1, y1, x2);
    hsm2_vli_modsub(x2, x1, t5, curve->p);
    hsm2_vli_modMult_fast(curve,y2, y2, x2);
    hsm2_vli_modsub(y2, y2, y1, curve->p);
    hsm2_vli_set(x2, t5);
}

#if !HSM2_CONSTANT_TIME
static void hsm2_xycz_addc(const hsm2_curve_t *curve,uint64_t * x1, uint64_t * y1, uint64_t * x2, uint64_t * y2)
{
    uint64_t t5[HSM2_NUM_DIGITS];
    uint64_t t6[HSM2_NUM_DIGITS];
    uint64_t t7[HSM2_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }

    hsm2_vli_modsub(t5, x2, x1, curve->p);
    hsm2_vli_modSquare_fast(curve,t5, t5);
    hsm2_vli_modMult_fast(curve,x1, x1, t5);
    hsm2_vli_modMult_fast(curve,x2, x2, t5);
    hsm2_vli_modadd(t5, y2, y1, curve->p);
    hsm2_vli_modsub(y2, y2, y1, curve->p);
    hsm2_vli_modsub(t6, x2, x1, curve->p);
    hsm2_vli_modMult_fast(curve,y1, y1, t6);
    hsm2_vli_modadd(t6, x1, x2, curve->p);
    hsm2_vli_modSquare_fast(curve,x2, y2);
    hsm2_vli_modsub(x2, x2, t6, curve->p);
    hsm2_vli_modsub(t7, x1, x2, curve->p);
    hsm2_vli_modMult_fast(curve,y2, y2, t7);
    hsm2_vli_modsub(y2, y2, y1, curve->p);
    hsm2_vli_modSquare_fast(curve,t7, t5);
    hsm2_vli_modsub(t7, t7, t6, curve->p);
    hsm2_vli_modsub(t6, t7, x1, curve->p);
    hsm2_vli_modMult_fast(curve,t6, t6, t5);
    hsm2_vli_modsub(y1, t6, y1, curve->p);
    hsm2_vli_set(x1, t7);
}
#endif


static void hsm2_eccpoint_mult(const hsm2_curve_t *curve,struct hsm2_point_t * result, struct hsm2_point_t * point, uint64_t * scalar, uint64_t * initialz)
{
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
#if HSM2_CONSTANT_TIME
    (void)hct_ecc_scalar_mul(curve->p,curve->a_inv,HSM2_NUM_DIGITS,HSM2_BYTES*8,point->x,point->y,scalar,initialz,result->x,result->y);
#else

    if(hsm2_vli_iszero(scalar))
    {
        hsm2_vli_clear(result->x);
        hsm2_vli_clear(result->y);
        return;
    }
    if((hsm2_vli_numbits(scalar)==1) && (scalar[0]==1))
    {
        hsm2_vli_set(result->x,point->x);
        hsm2_vli_set(result->y,point->y);
        return;
    }

    uint64_t Rx[2][HSM2_NUM_DIGITS];
    uint64_t Ry[2][HSM2_NUM_DIGITS];
    uint64_t z[HSM2_NUM_DIGITS];
    int i, nb;

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }

    hsm2_vli_set(Rx[1], point->x);
    hsm2_vli_set(Ry[1], point->y);
    hsm2_xycz_initial_double(curve,Rx[1], Ry[1], Rx[0], Ry[0], initialz);
    for(i = hsm2_vli_numbits(scalar) - 2; i > 0; --i)
    {
        nb = !hsm2_vli_testbit(scalar, i);
        hsm2_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
        hsm2_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    }
    nb = !hsm2_vli_testbit(scalar, 0);
    hsm2_xycz_addc(curve,Rx[1 - nb], Ry[1 - nb], Rx[nb], Ry[nb]);
    hsm2_vli_modsub(z, Rx[1], Rx[0], curve->p);
    hsm2_vli_modMult_fast(curve,z, z, Ry[1 - nb]);
    hsm2_vli_modMult_fast(curve,z, z, point->x);
    hsm2_vli_modinv(z, z, curve->p);
    hsm2_vli_modMult_fast(curve,z, z, point->y);
    hsm2_vli_modMult_fast(curve,z, z, Rx[1 - nb]);
    hsm2_xycz_add(curve,Rx[nb], Ry[nb], Rx[1 - nb], Ry[1 - nb]);
    hsm2_apply_z(curve,Rx[0], Ry[0], z);
    hsm2_vli_set(result->x, Rx[0]);
    hsm2_vli_set(result->y, Ry[0]);

#endif
}

static void hsm2_ecc_bytes2native(uint64_t * native, const uint8_t * bytes)
{
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        const uint8_t * digit = bytes + 8 * (HSM2_NUM_DIGITS - 1 - i);
        native[i] = ((uint64_t)digit[0] << 56) | ((uint64_t)digit[1] << 48) | ((uint64_t)digit[2] << 40) | ((uint64_t)digit[3] << 32)
                    | ((uint64_t)digit[4] << 24) | ((uint64_t)digit[5] << 16) | ((uint64_t)digit[6] << 8) | (uint64_t)digit[7];
    }
}

static void hsm2_ecc_native2bytes(uint8_t * bytes, const uint64_t * native)
{
    int i;

    for(i = 0; i < HSM2_NUM_DIGITS; i++)
    {
        uint8_t *digit = bytes + 8 * (HSM2_NUM_DIGITS - 1 - i);
        digit[0] = native[i] >> 56;
        digit[1] = native[i] >> 48;
        digit[2] = native[i] >> 40;
        digit[3] = native[i] >> 32;
        digit[4] = native[i] >> 24;
        digit[5] = native[i] >> 16;
        digit[6] = native[i] >> 8;
        digit[7] = native[i];
    }
}

static void hsm2_mod_sqrt(const hsm2_curve_t *curve,uint64_t * a)
{
    uint64_t p1[HSM2_NUM_DIGITS] = { 1 };
    uint64_t result[HSM2_NUM_DIGITS] = { 1 };
    int i;

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }

    hsm2_vli_add(p1, curve->p, p1);
    for(i = hsm2_vli_numbits(p1) - 1; i > 1; --i)
    {
        hsm2_vli_modSquare_fast(curve,result, result);
        if(hsm2_vli_testbit(p1, i))
            hsm2_vli_modMult_fast(curve,result, result, a);
    }
    hsm2_vli_set(a, result);
}

static bool hsm2_ecc_point_is_valid(const hsm2_curve_t *curve,const struct hsm2_point_t * point)
{
    uint64_t x[HSM2_NUM_DIGITS];
    uint64_t y[HSM2_NUM_DIGITS];
    uint64_t lhs[HSM2_NUM_DIGITS];
    uint64_t rhs[HSM2_NUM_DIGITS];

    if((curve==NULL) || (point==NULL))
    {
        return false;
    }
    if((hsm2_vli_cmp(curve->p,point->x) != 1) || (hsm2_vli_cmp(curve->p,point->y) != 1))
    {
        return false;
    }
    hsm2_vli_set(x,point->x);
    hsm2_vli_set(y,point->y);
    hsm2_vli_modSquare_fast(curve,lhs,y);
    hsm2_vli_modSquare_fast(curve,rhs,x);
    hsm2_vli_modsub(rhs,rhs,curve->a_inv,curve->p);
    hsm2_vli_modMult_fast(curve,rhs,rhs,x);
    hsm2_vli_modadd(rhs,rhs,curve->b,curve->p);
    return hsm2_vli_cmp(lhs,rhs)==0;
}

static bool hsm2_ecc_point_decompress(const hsm2_curve_t *curve,struct hsm2_point_t * point, const uint8_t * compressed)
{
    uint64_t rhs[HSM2_NUM_DIGITS];
    uint64_t check[HSM2_NUM_DIGITS];

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    if((point==NULL) || (compressed==NULL))
    {
        return false;
    }
    hsm2_ecc_bytes2native(point->x, compressed + 1);
    if(hsm2_vli_cmp(curve->p,point->x) != 1)
    {
        return false;
    }
    hsm2_vli_modSquare_fast(curve,point->y, point->x);
    hsm2_vli_modsub(point->y, point->y, curve->a_inv, curve->p);
    hsm2_vli_modMult_fast(curve,point->y, point->y, point->x);
    hsm2_vli_modadd(point->y, point->y, curve->b, curve->p);
    hsm2_vli_set(rhs,point->y);
    hsm2_mod_sqrt(curve,point->y);
    hsm2_vli_modSquare_fast(curve,check,point->y);
    if(hsm2_vli_cmp(check,rhs) != 0)
    {
        return false;
    }
    if((point->y[0] & 0x01) != (compressed[0] & 0x01))
    {
        hsm2_vli_sub(point->y, curve->p, point->y);
        if(hsm2_vli_cmp(curve->p,point->y) != 1)
        {
            return false;
        }
    }
    return true;
}

static void hsm2_vli_modmult(uint64_t * result, const uint64_t * left, const uint64_t * right,const uint64_t * mod)
{
    uint64_t product[2 * HSM2_NUM_DIGITS];
    uint64_t modmultiple[2 * HSM2_NUM_DIGITS];
    unsigned int digitshift, bitshift;
    unsigned int productbits;
    unsigned int modbits = hsm2_vli_numbits(mod);

    hsm2_vli_mult(product, left, right);
    productbits = hsm2_vli_numbits(product + HSM2_NUM_DIGITS);
    if(productbits)
        productbits += HSM2_NUM_DIGITS * 64;
    else
        productbits = hsm2_vli_numbits(product);
    if(productbits < modbits)
    {
        hsm2_vli_set(result, product);
        return;
    }
    hsm2_vli_clear(modmultiple);
    hsm2_vli_clear(modmultiple + HSM2_NUM_DIGITS);
    digitshift = (productbits - modbits) / 64;
    bitshift = (productbits - modbits) % 64;
    if(bitshift)
        modmultiple[digitshift + HSM2_NUM_DIGITS] = hsm2_vli_lshift(modmultiple + digitshift, mod, bitshift);
    else
        hsm2_vli_set(modmultiple + digitshift, mod);
    hsm2_vli_clear(result);
    result[0] = 1;
    while(productbits > HSM2_NUM_DIGITS * 64 || hsm2_vli_cmp(modmultiple, mod) >= 0)
    {
        int l_cmp = hsm2_vli_cmp(modmultiple + HSM2_NUM_DIGITS, product + HSM2_NUM_DIGITS);
        if(l_cmp < 0 || (l_cmp == 0 && hsm2_vli_cmp(modmultiple, product) <= 0))
        {
            if(hsm2_vli_sub(product, product, modmultiple))
                hsm2_vli_sub(product + HSM2_NUM_DIGITS, product + HSM2_NUM_DIGITS, result);
            hsm2_vli_sub(product + HSM2_NUM_DIGITS, product + HSM2_NUM_DIGITS, modmultiple + HSM2_NUM_DIGITS);
        }
        uint64_t carry = (modmultiple[HSM2_NUM_DIGITS] & 0x01) << 63;
        hsm2_vli_rshift1(modmultiple + HSM2_NUM_DIGITS);
        hsm2_vli_rshift1(modmultiple);
        modmultiple[HSM2_NUM_DIGITS - 1] |= carry;
        --productbits;
    }
    hsm2_vli_set(result, product);
}

static unsigned int hsm2_umax(unsigned int a, unsigned int b)
{
    return (a > b ? a : b);
}

int hsm2_public_key_from_private(const hsm2_curve_t *curve,hsm2_public_key_t public_key,const hsm2_private_key_t private_key)
{
    uint64_t lprivate[HSM2_NUM_DIGITS];
    struct hsm2_point_t lpublic;
    struct hsm2_point_t curve_g;

    if((public_key == NULL) || (private_key == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    hsm2_ecc_bytes2native(lprivate,private_key);
    if(hsm2_vli_iszero(lprivate) || (hsm2_vli_cmp(curve->n,lprivate) != 1))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));
    hsm2_eccpoint_mult(curve,&lpublic,&curve_g,lprivate,NULL);
    if(hsm2_eccpoint_iszero(&lpublic))
    {
        hsecure_zero(lprivate,sizeof(lprivate));
        return 0;
    }
    public_key[0] = 0x04;
    hsm2_ecc_native2bytes(public_key + 1,lpublic.x);
    hsm2_ecc_native2bytes(public_key + 1 + HSM2_BYTES,lpublic.y);
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hsm2_keygen(const hsm2_curve_t *curve,hsm2_public_key_t public_key, hsm2_private_key_t private_key)
{
    uint64_t lprivate[HSM2_NUM_DIGITS];
    int retry = 0;

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    do
    {
        if(!hsm2_get_random_number(lprivate) || (retry++ >= HSM2_MAX_RETRY))
        {
            hsecure_zero(lprivate,sizeof(lprivate));
            hsecure_zero(private_key,HSM2_PRIVATE_KEY_SIZE);
            hsecure_zero(public_key,HSM2_PUBLIC_KEY_SIZE);
            return 0;
        }
        hsm2_ecc_native2bytes(private_key,lprivate);
    }
    while(!hsm2_public_key_from_private(curve,public_key,private_key));
    hsecure_zero(lprivate,sizeof(lprivate));
    return 1;
}

int hsm2_ecdh_keygen(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const hsm2_private_key_t private_key,uint8_t shared_key[HSM2_BYTES])
{
    struct hsm2_point_t lpublic;
    struct hsm2_point_t product;
    uint64_t lprivate[HSM2_NUM_DIGITS];
    uint64_t lrandom[HSM2_NUM_DIGITS];
    int ret=0;

    if((public_key == NULL) || (private_key == NULL) || (shared_key == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    if(!hsm2_get_random_number(lrandom))
    {
        goto end;
    }
    if(!hsm2_ecc_point_decode(curve,&lpublic,public_key))
    {
        goto end;
    }
    hsm2_ecc_bytes2native(lprivate,private_key);
    if(hsm2_vli_iszero(lprivate) || (hsm2_vli_cmp(curve->n,lprivate) != 1))
    {
        goto end;
    }
    hsm2_eccpoint_mult(curve,&product, &lpublic, lprivate, lrandom);
    if(hsm2_eccpoint_iszero(&product))
    {
        goto end;
    }
    hsm2_ecc_native2bytes(shared_key, product.x);
    ret=1;
end:
    if(!ret)
    {
        hsecure_zero(shared_key,HSM2_BYTES);
    }
    hsecure_zero(lrandom,sizeof(lrandom));
    hsecure_zero(lprivate,sizeof(lprivate));
    return ret;
}

int hsm2_sign_digest(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const hsm2_digest_t digest,const hsm2_private_key_t random,hsm2_signature_t signature)
{
    uint64_t k[HSM2_NUM_DIGITS];
    uint64_t d[HSM2_NUM_DIGITS];
    uint64_t e[HSM2_NUM_DIGITS];
    uint64_t r[HSM2_NUM_DIGITS];
    uint64_t s[HSM2_NUM_DIGITS];
    uint64_t tmp[HSM2_NUM_DIGITS];
    uint64_t one[HSM2_NUM_DIGITS] = {1,0,0,0};
    uint64_t sum[HSM2_NUM_DIGITS];
    struct hsm2_point_t p;
    struct hsm2_point_t curve_g;
    int result=0;

    if((private_key == NULL) || (digest == NULL) || (random == NULL) || (signature == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    hsm2_ecc_bytes2native(d,private_key);
    if(hsm2_vli_iszero(d) || (hsm2_vli_cmp(curve->n,d) != 1))
    {
        goto cleanup;
    }
    hsm2_ecc_bytes2native(k,random);
    if(hsm2_vli_iszero(k))
    {
        goto cleanup;
    }
    hsm2_vli_modsub(k,k,curve->n,curve->n);
    if(hsm2_vli_iszero(k))
    {
        goto cleanup;
    }
    hsm2_ecc_bytes2native(e,digest);
    hsm2_vli_modmult_secret(e,e,one,curve->n);
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));
    hsm2_eccpoint_mult(curve,&p,&curve_g,k,NULL);
    if(hsm2_eccpoint_iszero(&p))
    {
        goto cleanup;
    }
    hsm2_vli_modmult_secret(tmp,p.x,one,curve->n);
    hsm2_vli_modadd(r,e,tmp,curve->n);
    if(hsm2_vli_iszero(r))
    {
        goto cleanup;
    }
    {
        hsm2_vli_modadd(sum,r,k,curve->n);
        if(hsm2_vli_iszero(sum))
        {
            goto cleanup;
        }
    }
    hsm2_vli_modadd(tmp,one,d,curve->n);
    hsm2_vli_modinv_secret(tmp,tmp,curve->n);
    hsm2_vli_modmult_secret(s,r,d,curve->n);
    hsm2_vli_modsub(s,k,s,curve->n);
    hsm2_vli_modmult_secret(s,s,tmp,curve->n);
    if(hsm2_vli_iszero(s))
    {
        goto cleanup;
    }
    hsm2_ecc_native2bytes(signature,r);
    hsm2_ecc_native2bytes(signature + HSM2_BYTES,s);
    result=1;
cleanup:
    if(!result)
    {
        hsecure_zero(signature,HSM2_SIGNATURE_SIZE);
    }
    hsecure_zero(k,sizeof(k));
    hsecure_zero(d,sizeof(d));
    hsecure_zero(e,sizeof(e));
    hsecure_zero(r,sizeof(r));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(one,sizeof(one));
    hsecure_zero(sum,sizeof(sum));
    hsecure_zero(&p,sizeof(p));
    return result;
}

int hsm2_sign_hash(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const hsm2_digest_t digest,hsm2_signature_t signature)
{
    int retry = 0;
    uint64_t k[HSM2_NUM_DIGITS];
    hsm2_private_key_t random;

    if(signature==NULL)
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    do
    {
        if(!hsm2_get_random_number(k) || (retry++ >= HSM2_MAX_RETRY))
        {
            hsecure_zero(k,sizeof(k));
            hsecure_zero(random,sizeof(random));
            hsecure_zero(signature,HSM2_SIGNATURE_SIZE);
            return 0;
        }
        hsm2_ecc_native2bytes(random,k);
        if(hsm2_sign_digest(curve,private_key,digest,random,signature))
        {
            hsecure_zero(k,sizeof(k));
            hsecure_zero(random,sizeof(random));
            return 1;
        }
    }
    while(1);
    return 0;
}

int hsm2_verify_hash(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const hsm2_digest_t digest,const hsm2_signature_t signature)
{
    uint64_t u1[HSM2_NUM_DIGITS], u2[HSM2_NUM_DIGITS];
    uint64_t z[HSM2_NUM_DIGITS];
    struct hsm2_point_t lpublic, sum;
    uint64_t rx[HSM2_NUM_DIGITS];
    uint64_t ry[HSM2_NUM_DIGITS];
    uint64_t tx[HSM2_NUM_DIGITS];
    uint64_t ty[HSM2_NUM_DIGITS];
    uint64_t tz[HSM2_NUM_DIGITS];
    uint64_t r[HSM2_NUM_DIGITS], s[HSM2_NUM_DIGITS];
    int i;

    if((public_key == NULL) || (digest == NULL) || (signature == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    struct hsm2_point_t curve_g;
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));

    if(!hsm2_ecc_point_decode(curve,&lpublic,public_key))
    {
        return 0;
    }
    hsm2_ecc_bytes2native(r,signature);
    hsm2_ecc_bytes2native(s,signature + HSM2_BYTES);
    if(hsm2_vli_iszero(r) || hsm2_vli_iszero(s))
    {
        return 0;
    }
    if((hsm2_vli_cmp(curve->n,r) != 1) || (hsm2_vli_cmp(curve->n,s) != 1))
    {
        return 0;
    }
    hsm2_vli_modadd(u2,r,s,curve->n);
    if(hsm2_vli_iszero(u2))
    {
        return 0;
    }
    hsm2_vli_set(u1,s);
    hsm2_vli_set(sum.x,lpublic.x);
    hsm2_vli_set(sum.y,lpublic.y);
    hsm2_vli_set(tx,curve_g.x);
    hsm2_vli_set(ty,curve_g.y);
    hsm2_vli_modsub(z,sum.x,tx,curve->p);
    hsm2_xycz_add(curve,tx,ty,sum.x,sum.y);
    hsm2_vli_modinv(z,z,curve->p);
    hsm2_apply_z(curve,sum.x,sum.y,z);
    struct hsm2_point_t * points[4] = { NULL, &curve_g, &lpublic, &sum };
    unsigned int numbits = hsm2_umax(hsm2_vli_numbits(u1),hsm2_vli_numbits(u2));
    if(numbits == 0)
    {
        return 0;
    }
    struct hsm2_point_t * point = points[(!!hsm2_vli_testbit(u1,numbits - 1)) | ((!!hsm2_vli_testbit(u2,numbits - 1)) << 1)];
    if(point == NULL)
    {
        return 0;
    }
    hsm2_vli_set(rx,point->x);
    hsm2_vli_set(ry,point->y);
    hsm2_vli_clear(z);
    z[0] = 1;
    for(i = numbits - 2; i >= 0; --i)
    {
        hsm2_eccpoint_double_jacobian(curve,rx,ry,z);
        int index = (!!hsm2_vli_testbit(u1,i)) | ((!!hsm2_vli_testbit(u2,i)) << 1);
        struct hsm2_point_t * current = points[index];
        if(current)
        {
            hsm2_vli_set(tx,current->x);
            hsm2_vli_set(ty,current->y);
            hsm2_apply_z(curve,tx,ty,z);
            hsm2_vli_modsub(tz,rx,tx,curve->p);
            hsm2_xycz_add(curve,tx,ty,rx,ry);
            hsm2_vli_modMult_fast(curve,z,z,tz);
        }
    }
    hsm2_vli_modinv(z,z,curve->p);
    hsm2_apply_z(curve,rx,ry,z);
    if(hsm2_vli_cmp(curve->n,rx) != 1)
    {
        hsm2_vli_sub(rx,rx,curve->n);
    }
    {
        uint64_t e[HSM2_NUM_DIGITS];
        uint64_t one[HSM2_NUM_DIGITS] = {1,0,0,0};
        hsm2_ecc_bytes2native(e,digest);
        hsm2_vli_modmult(e,e,one,curve->n);
        hsm2_vli_modadd(rx,e,rx,curve->n);
    }
    return (hsm2_vli_cmp(rx,r) == 0);
}

int hsm2_digest(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *id,size_t id_length,const uint8_t *message,size_t message_length,hsm2_digest_t digest)
{
    static const uint8_t default_id[] = "1234567812345678";
    uint8_t entl[2];
    uint8_t za[HSM2_DIGEST_SIZE];
    uint8_t a_bytes[HSM2_BYTES];
    uint8_t b_bytes[HSM2_BYTES];
    uint8_t gx_bytes[HSM2_BYTES];
    uint8_t gy_bytes[HSM2_BYTES];
    uint8_t px_bytes[HSM2_BYTES];
    uint8_t py_bytes[HSM2_BYTES];
    uint64_t a[HSM2_NUM_DIGITS];
    struct hsm2_point_t point;
    hsm3_context_t ctx;

    if((public_key == NULL) || (message == NULL) || (digest == NULL))
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    if(id == NULL)
    {
        id = default_id;
        id_length = sizeof(default_id)-1;
    }
    if(id_length > 0x1FFF)
    {
        return 0;
    }
    size_t id_bits = id_length * 8;
    entl[0] = (uint8_t)(id_bits >> 8);
    entl[1] = (uint8_t)id_bits;

    hsm2_vli_sub(a,curve->p,curve->a_inv);
    hsm2_ecc_native2bytes(a_bytes,a);
    hsm2_ecc_native2bytes(b_bytes,curve->b);
    hsm2_ecc_native2bytes(gx_bytes,curve->x);
    hsm2_ecc_native2bytes(gy_bytes,curve->y);
    if(!hsm2_ecc_point_decode(curve,&point,public_key))
    {
        return 0;
    }
    hsm2_ecc_native2bytes(px_bytes,point.x);
    hsm2_ecc_native2bytes(py_bytes,point.y);

    if(hsm3_starts(&ctx) != 0)
    {
        return 0;
    }
    hsm3_update(&ctx,entl,sizeof(entl));
    hsm3_update(&ctx,id,id_length);
    hsm3_update(&ctx,a_bytes,sizeof(a_bytes));
    hsm3_update(&ctx,b_bytes,sizeof(b_bytes));
    hsm3_update(&ctx,gx_bytes,sizeof(gx_bytes));
    hsm3_update(&ctx,gy_bytes,sizeof(gy_bytes));
    hsm3_update(&ctx,px_bytes,sizeof(px_bytes));
    hsm3_update(&ctx,py_bytes,sizeof(py_bytes));
    hsm3_finish(&ctx,za);

    if(hsm3_starts(&ctx) != 0)
    {
        return 0;
    }
    hsm3_update(&ctx,za,sizeof(za));
    hsm3_update(&ctx,message,message_length);
    hsm3_finish(&ctx,digest);
    return 1;
}

int hsm2_sign(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const uint8_t *id,size_t id_length,const uint8_t *message,size_t message_length,hsm2_signature_t signature)
{
    hsm2_public_key_t public_key;
    hsm2_digest_t digest;

    if(signature==NULL)
    {
        return 0;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    if(!hsm2_public_key_from_private(curve,public_key,private_key))
    {
        if(signature!=NULL)
        {
            hsecure_zero(signature,HSM2_SIGNATURE_SIZE);
        }
        return 0;
    }
    if(!hsm2_digest(curve,public_key,id,id_length,message,message_length,digest))
    {
        if(signature!=NULL)
        {
            hsecure_zero(signature,HSM2_SIGNATURE_SIZE);
        }
        return 0;
    }
    {
        int ok=hsm2_sign_hash(curve,private_key,digest,signature);
        if(!ok && (signature!=NULL))
        {
            hsecure_zero(signature,HSM2_SIGNATURE_SIZE);
        }
        return ok;
    }
}

int hsm2_verify(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *id,size_t id_length,const uint8_t *message,size_t message_length,const hsm2_signature_t signature)
{
    hsm2_digest_t digest;

    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    if(!hsm2_digest(curve,public_key,id,id_length,message,message_length,digest))
    {
        return 0;
    }
    return hsm2_verify_hash(curve,public_key,digest,signature);
}

/*
 * DER编码辅助函数。SM2_Ciphertext使用DER编码,不是裸C1C3C2。
 */
static size_t hsm2_der_length_size(size_t length)
{
    if(length<128)
    {
        return 1;
    }
    size_t bytes=0;
    while(length!=0)
    {
        bytes++;
        length>>=8;
    }
    return bytes+1;
}

static int hsm2_der_put_length(uint8_t *buffer,size_t capacity,size_t *offset,size_t length)
{
    if((buffer==NULL) || (offset==NULL))
    {
        return 0;
    }
    if(length<128)
    {
        if(*offset>=capacity)
        {
            return 0;
        }
        buffer[(*offset)++]=(uint8_t)length;
        return 1;
    }
    size_t bytes=0;
    size_t value=length;
    while(value!=0)
    {
        bytes++;
        value>>=8;
    }
    if((*offset+1+bytes)>capacity)
    {
        return 0;
    }
    buffer[(*offset)++]=(uint8_t)(0x80|bytes);
    for(size_t i=0; i<bytes; i++)
    {
        buffer[(*offset)++]=(uint8_t)(length>>(8*(bytes-1-i)));
    }
    return 1;
}

static size_t hsm2_der_integer_size(const uint64_t *value)
{
    uint8_t bytes[HSM2_BYTES];
    hsm2_ecc_native2bytes(bytes,value);
    size_t offset=0;
    while((offset<HSM2_BYTES-1) && (bytes[offset]==0))
    {
        offset++;
    }
    size_t length=HSM2_BYTES-offset;
    if((bytes[offset]&0x80)!=0)
    {
        length++;
    }
    return 1+hsm2_der_length_size(length)+length;
}

static int hsm2_der_put_integer(uint8_t *buffer,size_t capacity,size_t *offset,const uint64_t *value)
{
    uint8_t bytes[HSM2_BYTES];
    hsm2_ecc_native2bytes(bytes,value);
    size_t start=0;
    while((start<HSM2_BYTES-1) && (bytes[start]==0))
    {
        start++;
    }
    size_t length=HSM2_BYTES-start;
    size_t prefix=((bytes[start]&0x80)!=0)?1:0;
    if((*offset+1+hsm2_der_length_size(length+prefix)+length+prefix)>capacity)
    {
        return 0;
    }
    buffer[(*offset)++]=0x02;
    if(!hsm2_der_put_length(buffer,capacity,offset,length+prefix))
    {
        return 0;
    }
    if(prefix!=0)
    {
        buffer[(*offset)++]=0;
    }
    memcpy(&buffer[*offset],&bytes[start],length);
    *offset+=length;
    return 1;
}

static int hsm2_der_get_length(const uint8_t *buffer,size_t length,size_t *offset,size_t *value)
{
    if((buffer==NULL) || (offset==NULL) || (value==NULL) || (*offset>=length))
    {
        return 0;
    }
    uint8_t first=buffer[(*offset)++];
    if(first<128)
    {
        *value=first;
        return 1;
    }
    size_t bytes=first&0x7f;
    if((bytes==0) || (bytes>sizeof(size_t)) || ((*offset+bytes)>length))
    {
        return 0;
    }
    if(buffer[*offset]==0)
    {
        return 0;
    }
    size_t result=0;
    for(size_t i=0; i<bytes; i++)
    {
        if(result>(SIZE_MAX>>8))
        {
            return 0;
        }
        result=(result<<8)|buffer[(*offset)++];
    }
    if(result<128)
    {
        return 0;
    }
    *value=result;
    return 1;
}

static int hsm2_der_get_tlv(const uint8_t *buffer,size_t length,size_t *offset,uint8_t tag,const uint8_t **value,size_t *value_length)
{
    if((buffer==NULL) || (offset==NULL) || (value==NULL) || (value_length==NULL) || (*offset>=length))
    {
        return 0;
    }
    if(buffer[(*offset)++]!=tag)
    {
        return 0;
    }
    size_t content_length=0;
    if(!hsm2_der_get_length(buffer,length,offset,&content_length))
    {
        return 0;
    }
    if(content_length>(length-*offset))
    {
        return 0;
    }
    *value=&buffer[*offset];
    *value_length=content_length;
    *offset+=content_length;
    return 1;
}

static int hsm2_der_get_integer32(const uint8_t *value,size_t length,uint8_t output[HSM2_BYTES])
{
    if((value==NULL) || (length==0) || (length>HSM2_BYTES+1))
    {
        return 0;
    }
    if((value[0]&0x80)!=0)
    {
        /*
         * DER INTEGER为有符号数,坐标必须使用前导0表示正数。
         */
        return 0;
    }
    if(value[0]==0)
    {
        if((length>1) && ((value[1]&0x80)==0))
        {
            return 0;
        }
        value++;
        length--;
    }
    else if(length>HSM2_BYTES)
    {
        return 0;
    }
    memset(output,0,HSM2_BYTES);
    if(length>0)
    {
        memcpy(&output[HSM2_BYTES-length],value,length);
    }
    return 1;
}

/*
 * SM2的SM3计数器KDF: KDF(x2||y2,len)与输入逐字节异或。
 */
static int hsm2_kdf_xor(const uint8_t x2[HSM2_BYTES],const uint8_t y2[HSM2_BYTES],const uint8_t *input,uint8_t *output,size_t length)
{
    uint8_t buffer[HSM2_BYTES*2+4];
    uint8_t digest[HSM2_DIGEST_SIZE];
    int ret=0;

    if(length>((size_t)UINT32_MAX*HSM2_DIGEST_SIZE))
    {
        return 0;
    }
    memcpy(buffer,x2,HSM2_BYTES);
    memcpy(&buffer[HSM2_BYTES],y2,HSM2_BYTES);
    size_t offset=0;
    uint32_t counter=1;
    while(offset<length)
    {
        buffer[HSM2_BYTES*2+0]=(uint8_t)(counter>>24);
        buffer[HSM2_BYTES*2+1]=(uint8_t)(counter>>16);
        buffer[HSM2_BYTES*2+2]=(uint8_t)(counter>>8);
        buffer[HSM2_BYTES*2+3]=(uint8_t)counter;
        hsm3_context_t ctx;
        if(hsm3_starts(&ctx)!=0)
        {
            goto done;
        }
        if((hsm3_update(&ctx,buffer,sizeof(buffer))!=0)
                || (hsm3_finish(&ctx,digest)!=0))
        {
            goto done;
        }
        size_t copy_length=length-offset;
        if(copy_length>sizeof(digest))
        {
            copy_length=sizeof(digest);
        }
        for(size_t i=0; i<copy_length; i++)
        {
            output[offset+i]=(uint8_t)(input[offset+i]^digest[i]);
        }
        offset+=copy_length;
        counter++;
    }
    ret=1;
done:
    hsecure_zero(buffer,sizeof(buffer));
    hsecure_zero(digest,sizeof(digest));
    return ret;
}

static int hsm2_compute_c3(const uint8_t x2[HSM2_BYTES],const uint8_t *message,size_t message_length,const uint8_t y2[HSM2_BYTES],uint8_t digest[HSM2_DIGEST_SIZE])
{
    hsm3_context_t ctx;
    if(hsm3_starts(&ctx)!=0)
    {
        return 0;
    }
    if((hsm3_update(&ctx,x2,HSM2_BYTES)!=0)
            || ((message_length>0) && (hsm3_update(&ctx,message,message_length)!=0))
            || (hsm3_update(&ctx,y2,HSM2_BYTES)!=0)
            || (hsm3_finish(&ctx,digest)!=0))
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return 0;
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return 1;
}

/*
 * 返回值: 1=成功,0=随机数无效,-1=参数错误。
 */
static int hsm2_encrypt_core(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *message,size_t message_length,const hsm2_private_key_t random,uint8_t *ciphertext,size_t *ciphertext_length)
{
    struct hsm2_point_t lpublic;
    struct hsm2_point_t curve_g;
    struct hsm2_point_t c1;
    struct hsm2_point_t shared;
    uint64_t k[HSM2_NUM_DIGITS];
    uint8_t x2[HSM2_BYTES];
    uint8_t y2[HSM2_BYTES];
    uint8_t c3[HSM2_DIGEST_SIZE];
    int ret=-1;

    if(ciphertext_length==NULL)
    {
        return -1;
    }
    size_t capacity=*ciphertext_length;
    *ciphertext_length=0;
    if((public_key==NULL) || (random==NULL) || (ciphertext==NULL))
    {
        return -1;
    }
    if((message_length>0) && (message==NULL))
    {
        return -1;
    }
    if(message_length>(SIZE_MAX/2))
    {
        return -1;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    if(!hsm2_ecc_point_decode(curve,&lpublic,public_key) || hsm2_eccpoint_iszero(&lpublic))
    {
        goto done;
    }
    hsm2_ecc_bytes2native(k,random);
    if(hsm2_vli_cmp(curve->n,k)!=1)
    {
        hsm2_vli_modsub(k,k,curve->n,curve->n);
    }
    if(hsm2_vli_iszero(k) || (hsm2_vli_cmp(curve->n,k)!=1))
    {
        ret=0;
        goto done;
    }
    memcpy(&curve_g.x,curve->x,sizeof(curve->x));
    memcpy(&curve_g.y,curve->y,sizeof(curve->y));
    hsm2_eccpoint_mult(curve,&c1,&curve_g,k,NULL);
    if(hsm2_eccpoint_iszero(&c1))
    {
        goto done;
    }
    hsm2_eccpoint_mult(curve,&shared,&lpublic,k,NULL);
    if(hsm2_eccpoint_iszero(&shared))
    {
        goto done;
    }
    hsm2_ecc_native2bytes(x2,shared.x);
    hsm2_ecc_native2bytes(y2,shared.y);

    size_t c3_length=1+hsm2_der_length_size(HSM2_DIGEST_SIZE)+HSM2_DIGEST_SIZE;
    size_t c2_length=1+hsm2_der_length_size(message_length)+message_length;
    size_t content_length=hsm2_der_integer_size(c1.x)+hsm2_der_integer_size(c1.y)+c3_length+c2_length;
    size_t total_length=1+hsm2_der_length_size(content_length)+content_length;
    if(capacity<total_length)
    {
        goto done;
    }
    size_t offset=0;
    ciphertext[offset++]=0x30;
    if(!hsm2_der_put_length(ciphertext,capacity,&offset,content_length)
            || !hsm2_der_put_integer(ciphertext,capacity,&offset,c1.x)
            || !hsm2_der_put_integer(ciphertext,capacity,&offset,c1.y))
    {
        goto done;
    }
    if((offset+1+hsm2_der_length_size(HSM2_DIGEST_SIZE)+HSM2_DIGEST_SIZE)>capacity)
    {
        goto done;
    }
    ciphertext[offset++]=0x04;
    if(!hsm2_der_put_length(ciphertext,capacity,&offset,HSM2_DIGEST_SIZE))
    {
        goto done;
    }
    uint8_t *c3_output=&ciphertext[offset];
    offset+=HSM2_DIGEST_SIZE;
    if((offset+1+hsm2_der_length_size(message_length)+message_length)>capacity)
    {
        goto done;
    }
    ciphertext[offset++]=0x04;
    if(!hsm2_der_put_length(ciphertext,capacity,&offset,message_length))
    {
        goto done;
    }
    {
        uint8_t *c2_output=&ciphertext[offset];
        if(!hsm2_kdf_xor(x2,y2,message,c2_output,message_length))
        {
            goto done;
        }
        offset+=message_length;
        if(!hsm2_compute_c3(x2,message,message_length,y2,c3))
        {
            goto done;
        }
        memcpy(c3_output,c3,sizeof(c3));
    }
    if(offset!=total_length)
    {
        goto done;
    }
    *ciphertext_length=total_length;
    ret=1;
done:
    if(ret!=1)
    {
        if((ciphertext!=NULL) && (capacity>0))
        {
            hsecure_zero(ciphertext,capacity);
        }
    }
    hsecure_zero(k,sizeof(k));
    hsecure_zero(x2,sizeof(x2));
    hsecure_zero(y2,sizeof(y2));
    hsecure_zero(c3,sizeof(c3));
    hsecure_zero(&lpublic,sizeof(lpublic));
    hsecure_zero(&curve_g,sizeof(curve_g));
    hsecure_zero(&c1,sizeof(c1));
    hsecure_zero(&shared,sizeof(shared));
    return ret;
}

int hsm2_encrypt_with_random(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *message,size_t message_length,const hsm2_private_key_t random,uint8_t *ciphertext,size_t *ciphertext_length)
{
    if(hsm2_encrypt_core(curve,public_key,message,message_length,random,ciphertext,ciphertext_length)>0)
    {
        return 1;
    }
    return 0;
}

int hsm2_encrypt(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *message,size_t message_length,uint8_t *ciphertext,size_t *ciphertext_length)
{
    uint64_t k[HSM2_NUM_DIGITS];
    hsm2_private_key_t random;
    int retry=0;

    if((public_key==NULL) || (ciphertext==NULL) || (ciphertext_length==NULL) || ((message_length>0) && (message==NULL)))
    {
        if(ciphertext_length!=NULL)
        {
            *ciphertext_length=0;
        }
        return 0;
    }
    while(retry++<HSM2_MAX_RETRY)
    {
        if(!hsm2_get_random_number(k))
        {
            break;
        }
        hsm2_ecc_native2bytes(random,k);
        int result=hsm2_encrypt_core(curve,public_key,message,message_length,random,ciphertext,ciphertext_length);
        if(result>0)
        {
            hsecure_zero(k,sizeof(k));
            hsecure_zero(random,sizeof(random));
            return 1;
        }
        if(result<0)
        {
            break;
        }
    }
    hsecure_zero(k,sizeof(k));
    hsecure_zero(random,sizeof(random));
    return 0;
}

int hsm2_decrypt(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *message,size_t *message_length)
{
    const uint8_t *sequence=NULL;
    size_t sequence_length=0;
    const uint8_t *c1x_value=NULL;
    const uint8_t *c1y_value=NULL;
    const uint8_t *c3_value=NULL;
    const uint8_t *c2_value=NULL;
    size_t c1x_length=0;
    size_t c1y_length=0;
    size_t c3_length=0;
    size_t c2_length=0;
    uint8_t c1x[HSM2_BYTES];
    uint8_t c1y[HSM2_BYTES];
    uint8_t public_key[HSM2_PUBLIC_KEY_SIZE];
    uint8_t x2[HSM2_BYTES];
    uint8_t y2[HSM2_BYTES];
    uint8_t digest[HSM2_DIGEST_SIZE];
    uint64_t d[HSM2_NUM_DIGITS];
    uint64_t lrandom[HSM2_NUM_DIGITS];
    struct hsm2_point_t point;
    struct hsm2_point_t shared;
    size_t capacity=0;
    int ret=0;

    if(message_length==NULL)
    {
        return 0;
    }
    capacity=*message_length;
    *message_length=0;
    if((private_key==NULL) || (ciphertext==NULL) || (ciphertext_length==0))
    {
        goto done;
    }
    if((message==NULL) && (capacity>0))
    {
        goto done;
    }
    if(curve==NULL)
    {
        curve=&hsm2_curve_sm2;
    }
    {
        size_t offset=0;
        if(!hsm2_der_get_tlv(ciphertext,ciphertext_length,&offset,0x30,&sequence,&sequence_length) || (offset!=ciphertext_length))
        {
            goto done;
        }
        offset=0;
        const uint8_t *value=NULL;
        size_t value_length=0;
        if(!hsm2_der_get_tlv(sequence,sequence_length,&offset,0x02,&value,&value_length))
        {
            goto done;
        }
        c1x_value=value;
        c1x_length=value_length;
        if(!hsm2_der_get_tlv(sequence,sequence_length,&offset,0x02,&value,&value_length))
        {
            goto done;
        }
        c1y_value=value;
        c1y_length=value_length;
        if(!hsm2_der_get_tlv(sequence,sequence_length,&offset,0x04,&value,&value_length))
        {
            goto done;
        }
        c3_value=value;
        c3_length=value_length;
        if(!hsm2_der_get_tlv(sequence,sequence_length,&offset,0x04,&value,&value_length))
        {
            goto done;
        }
        c2_value=value;
        c2_length=value_length;
        if(offset!=sequence_length)
        {
            goto done;
        }
    }
    if(c3_length!=HSM2_DIGEST_SIZE)
    {
        goto done;
    }
    if(!hsm2_der_get_integer32(c1x_value,c1x_length,c1x) || !hsm2_der_get_integer32(c1y_value,c1y_length,c1y))
    {
        goto done;
    }
    public_key[0]=0x04;
    memcpy(&public_key[1],c1x,HSM2_BYTES);
    memcpy(&public_key[1+HSM2_BYTES],c1y,HSM2_BYTES);
    if(!hsm2_ecc_point_decode(curve,&point,public_key) || hsm2_eccpoint_iszero(&point))
    {
        goto done;
    }
    hsm2_ecc_bytes2native(d,private_key);
    if(hsm2_vli_iszero(d) || (hsm2_vli_cmp(curve->n,d)!=1))
    {
        goto done;
    }
    if(c2_length>capacity)
    {
        goto done;
    }
    if(!hsm2_get_random_number(lrandom))
    {
        goto done;
    }
    hsm2_eccpoint_mult(curve,&shared,&point,d,lrandom);
    if(hsm2_eccpoint_iszero(&shared))
    {
        goto done;
    }
    hsm2_ecc_native2bytes(x2,shared.x);
    hsm2_ecc_native2bytes(y2,shared.y);
    if(!hsm2_kdf_xor(x2,y2,c2_value,message,c2_length))
    {
        goto done;
    }
    if(!hsm2_compute_c3(x2,message,c2_length,y2,digest))
    {
        goto done;
    }
    if(hconstant_time_memcmp(digest,c3_value,HSM2_DIGEST_SIZE)!=0)
    {
        goto done;
    }
    *message_length=c2_length;
    ret=1;
done:
    if(!ret)
    {
        if((message!=NULL) && (capacity>0))
        {
            hsecure_zero(message,capacity);
        }
        *message_length=0;
    }
    hsecure_zero(c1x,sizeof(c1x));
    hsecure_zero(c1y,sizeof(c1y));
    hsecure_zero(public_key,sizeof(public_key));
    hsecure_zero(x2,sizeof(x2));
    hsecure_zero(y2,sizeof(y2));
    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(d,sizeof(d));
    hsecure_zero(lrandom,sizeof(lrandom));
    hsecure_zero(&point,sizeof(point));
    hsecure_zero(&shared,sizeof(shared));
    return ret;
}
