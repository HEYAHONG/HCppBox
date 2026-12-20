/***************************************************************
 * Name:      hecdsa_bin.c
 * Purpose:   实现二进制域曲线ECDSA/ECDH接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa_bin.h"
#include "hdefaults.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../hconstanttime_ecc.h"
#include "string.h"

/*
 * 二进制域曲线 y^2+x*y=x^3+a*x^2+b。
 *
 * 域运算由hgf2m提供；点运算采用仿射坐标,与OpenSSL ec2_smpl.c的公式一致。
 * ECDSA所需的模n整数运算以576位大数实现。
 */

#define HECDSA_BIN_LIMBS                (HGF2M_MAX_LIMBS)
#define HECDSA_BIN_LIMBS2               (HECDSA_BIN_LIMBS * 2)
#define HECDSA_BIN_MAX_RETRY            (1024)

typedef struct hecdsa_bin_uint hecdsa_bin_uint_t;
struct hecdsa_bin_uint
{
    uint64_t limb[HECDSA_BIN_LIMBS];
};

typedef struct hecdsa_bin_uint2 hecdsa_bin_uint2_t;
struct hecdsa_bin_uint2
{
    uint64_t limb[HECDSA_BIN_LIMBS2];
};

typedef struct hecdsa_bin_ctx hecdsa_bin_ctx_t;
struct hecdsa_bin_ctx
{
    hgf2m_field_t field;
    hgf2m_t a;
    hgf2m_t b;
    hecdsa_bin_uint_t n;
    uint32_t nbits;
};

typedef struct hecdsa_bin_point hecdsa_bin_point_t;
struct hecdsa_bin_point
{
    hgf2m_t x;
    hgf2m_t y;
    bool infinity;
};

/*
 * 576位整数运算,低位字在前。
 */
static void hecdsa_bin_uint_zero(hecdsa_bin_uint_t *value)
{
    memset(value,0,sizeof(*value));
}

static void hecdsa_bin_uint_from_bytes(hecdsa_bin_uint_t *value,const uint8_t *bytes,size_t bytes_length)
{
    hecdsa_bin_uint_zero(value);
    for(size_t i = 0; i < bytes_length; i++)
    {
        value->limb[i / 8] |= ((uint64_t)bytes[bytes_length - 1 - i]) << ((i % 8) * 8);
    }
}

static void hecdsa_bin_uint_to_bytes(uint8_t *bytes,size_t bytes_length,const hecdsa_bin_uint_t *value)
{
    for(size_t i = 0; i < bytes_length; i++)
    {
        bytes[bytes_length - 1 - i] = (uint8_t)(value->limb[i / 8] >> ((i % 8) * 8));
    }
}

#if HECDSA_BIN_CONSTANT_TIME
static int hecdsa_bin_uint_cmp(const hecdsa_bin_uint_t *left,const hecdsa_bin_uint_t *right)
{
    uint64_t borrow=0;
    uint64_t aggregate=0;
    uint64_t word=0;
    for(size_t i=0;i<HECDSA_BIN_LIMBS;i++)
    {
        aggregate|=(left->limb[i]^right->limb[i]);
        borrow=hct_sub_word(left->limb[i],right->limb[i],borrow,&word);
    }
    uint64_t is_equal=hconstant_time_is_zero_u64(aggregate);
    int64_t sign=(int64_t)1-(int64_t)(borrow<<1);
    return (int)(sign*(int64_t)(is_equal^1u));
}
#else
static int hecdsa_bin_uint_cmp(const hecdsa_bin_uint_t *left,const hecdsa_bin_uint_t *right)
{
    for(int i = HECDSA_BIN_LIMBS - 1; i >= 0; i--)
    {
        if(left->limb[i] > right->limb[i])
        {
            return 1;
        }
        if(left->limb[i] < right->limb[i])
        {
            return -1;
        }
    }
    return 0;
}
#endif

#if HECDSA_BIN_CONSTANT_TIME
static bool hecdsa_bin_uint_is_zero(const hecdsa_bin_uint_t *value)
{
    uint64_t aggregate=0;
    for(size_t i = 0; i < HECDSA_BIN_LIMBS; i++)
    {
        aggregate|=value->limb[i];
    }
    return hconstant_time_is_zero_u64(aggregate)!=0;
}
#else
static bool hecdsa_bin_uint_is_zero(const hecdsa_bin_uint_t *value)
{
    for(size_t i = 0; i < HECDSA_BIN_LIMBS; i++)
    {
        if(value->limb[i] != 0)
        {
            return false;
        }
    }
    return true;
}
#endif

static uint32_t hecdsa_bin_uint_bits(const hecdsa_bin_uint_t *value)
{
    for(int i = HECDSA_BIN_LIMBS - 1; i >= 0; i--)
    {
        if(value->limb[i] != 0)
        {
            uint64_t word = value->limb[i];
            uint32_t bits = 0;
            while(word != 0)
            {
                word >>= 1;
                bits++;
            }
            return (uint32_t)i * 64 + bits;
        }
    }
    return 0;
}

static bool hecdsa_bin_uint_bit(const hecdsa_bin_uint_t *value,uint32_t bit)
{
    return (value->limb[bit / 64] & ((uint64_t)1 << (bit % 64))) != 0;
}

/*
 * 64位加减与乘法基础运算。
 *
 * 统一使用32位半字实现64x64->128乘法与进位/借位，
 * 不依赖编译器扩展（如__int128），保证所有平台行为一致。
 */
static uint64_t hecdsa_bin_add_carry(uint64_t left,uint64_t right,uint64_t carry_in,uint64_t *result)
{
    uint64_t sum = left + right;
    uint64_t carry = (sum < left);
    uint64_t total = sum + carry_in;
    carry += (total < sum);
    *result = total;
    return carry;
}

static uint64_t hecdsa_bin_sub_borrow(uint64_t left,uint64_t right,uint64_t borrow_in,uint64_t *result)
{
    uint64_t difference = left - right;
    uint64_t borrow = (left < right);
    uint64_t total = difference - borrow_in;
    borrow += (difference < borrow_in);
    *result = total;
    return borrow;
}

static void hecdsa_bin_mul64(uint64_t left,uint64_t right,uint64_t *high,uint64_t *low)
{
    uint64_t left_low = left & 0xffffffffu;
    uint64_t left_high = left >> 32;
    uint64_t right_low = right & 0xffffffffu;
    uint64_t right_high = right >> 32;
    uint64_t product_low = left_low * right_low;
    uint64_t product_mid1 = left_low * right_high;
    uint64_t product_mid2 = left_high * right_low;
    uint64_t product_high = left_high * right_high;
    uint64_t middle = (product_low >> 32) + (product_mid1 & 0xffffffffu) + (product_mid2 & 0xffffffffu);

    *low = (product_low & 0xffffffffu) | (middle << 32);
    *high = product_high + (product_mid1 >> 32) + (product_mid2 >> 32) + (middle >> 32);
}

static void hecdsa_bin_uint_add(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *left,const hecdsa_bin_uint_t *right)
{
    uint64_t carry = 0;
    for(size_t i = 0; i < HECDSA_BIN_LIMBS; i++)
    {
        carry = hecdsa_bin_add_carry(left->limb[i],right->limb[i],carry,&result->limb[i]);
    }
}

#if !HECDSA_BIN_CONSTANT_TIME
static void hecdsa_bin_uint_sub(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *left,const hecdsa_bin_uint_t *right)
{
    uint64_t borrow = 0;
    for(size_t i = 0; i < HECDSA_BIN_LIMBS; i++)
    {
        borrow = hecdsa_bin_sub_borrow(left->limb[i],right->limb[i],borrow,&result->limb[i]);
    }
}
#endif


static void hecdsa_bin_uint_sub_small(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *left,uint32_t value)
{
    uint64_t borrow = value;
    for(size_t i = 0; i < HECDSA_BIN_LIMBS; i++)
    {
        borrow = hecdsa_bin_sub_borrow(left->limb[i],0,borrow,&result->limb[i]);
    }
}

static void hecdsa_bin_uint_rshift(hecdsa_bin_uint_t *value,uint32_t bits)
{
    uint32_t words = bits / 64;
    uint32_t shift = bits % 64;

    if(words >= HECDSA_BIN_LIMBS)
    {
        hecdsa_bin_uint_zero(value);
        return;
    }
    for(size_t i = 0; i < HECDSA_BIN_LIMBS; i++)
    {
        uint64_t current = ((i + words) < HECDSA_BIN_LIMBS) ? value->limb[i + words] : 0;
        uint64_t next = ((i + words + 1) < HECDSA_BIN_LIMBS) ? value->limb[i + words + 1] : 0;
        if(shift == 0)
        {
            value->limb[i] = current;
        }
        else
        {
            value->limb[i] = (current >> shift) | (next << (64 - shift));
        }
    }
}

/*
 * 将source模mod约减,source为source_length个64位字。
 */
#if HECDSA_BIN_CONSTANT_TIME
static void hecdsa_bin_reduce(hecdsa_bin_uint_t *result,const uint64_t *source,size_t source_length,const hecdsa_bin_uint_t *mod)
{
    hecdsa_bin_uint_t remainder;
    hecdsa_bin_uint_t difference;

    hecdsa_bin_uint_zero(&remainder);
    size_t total_bits=source_length*64;
    size_t reduced_bits=2*(size_t)hecdsa_bin_uint_bits(mod);
    if((reduced_bits>0)&&(reduced_bits<total_bits))
    {
        total_bits=reduced_bits;
    }
    for(size_t bit=total_bits;bit>0;bit--)
    {
        size_t index=bit-1;
        uint64_t carry=(source[index/64]>>(index%64))&1u;
        for(size_t k = 0; k < HECDSA_BIN_LIMBS; k++)
        {
            uint64_t next = remainder.limb[k] >> 63;
            remainder.limb[k] = (remainder.limb[k] << 1) | carry;
            carry = next;
        }
        uint64_t borrow=0;
        for(size_t k=0;k<HECDSA_BIN_LIMBS;k++)
        {
            borrow=hct_sub_word(remainder.limb[k],mod->limb[k],borrow,&difference.limb[k]);
        }
        uint64_t take=(uint64_t)((carry!=0)||(borrow==0));
        uint64_t mask=hconstant_time_mask_u64(take);
        for(size_t k=0;k<HECDSA_BIN_LIMBS;k++)
        {
            remainder.limb[k]=(difference.limb[k]&mask)|(remainder.limb[k]&(~mask));
        }
    }
    *result = remainder;
    hsecure_zero(&difference,sizeof(difference));
}
#else
static void hecdsa_bin_reduce(hecdsa_bin_uint_t *result,const uint64_t *source,size_t source_length,const hecdsa_bin_uint_t *mod)
{
    hecdsa_bin_uint_t remainder;
    int highest = -1;

    hecdsa_bin_uint_zero(&remainder);
    for(int i = (int)source_length - 1; i >= 0; i--)
    {
        if(source[i] != 0)
        {
            uint64_t word = source[i];
            int bits = 0;
            while(word != 0)
            {
                word >>= 1;
                bits++;
            }
            highest = i * 64 + bits - 1;
            break;
        }
    }
    for(int i = highest; i >= 0; i--)
    {
        uint64_t carry = ((source[i / 64] >> (i % 64)) & 1u);
        for(size_t k = 0; k < HECDSA_BIN_LIMBS; k++)
        {
            uint64_t next = remainder.limb[k] >> 63;
            remainder.limb[k] = (remainder.limb[k] << 1) | carry;
            carry = next;
        }
        if(hecdsa_bin_uint_cmp(&remainder,mod) >= 0)
        {
            hecdsa_bin_uint_sub(&remainder,&remainder,mod);
        }
    }
    *result = remainder;
}
#endif

static void hecdsa_bin_mod_mul(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *left,const hecdsa_bin_uint_t *right,const hecdsa_bin_uint_t *mod)
{
    hecdsa_bin_uint2_t product;

    memset(&product,0,sizeof(product));
    for(size_t i = 0; i < HECDSA_BIN_LIMBS; i++)
    {
        uint64_t carry = 0;
        for(size_t j = 0; j < HECDSA_BIN_LIMBS; j++)
        {
            uint64_t high = 0;
            uint64_t low = 0;
            uint64_t sum = 0;
            uint64_t carry_low = 0;
            uint64_t carry_mid = 0;
            hecdsa_bin_mul64(left->limb[i],right->limb[j],&high,&low);
            carry_low = hecdsa_bin_add_carry(low,product.limb[i + j],0,&sum);
            carry_mid = hecdsa_bin_add_carry(sum,carry,0,&product.limb[i + j]);
            carry = high + carry_low + carry_mid;
        }
        product.limb[i + HECDSA_BIN_LIMBS] = carry;
    }
    hecdsa_bin_reduce(result,product.limb,HECDSA_BIN_LIMBS2,mod);
}

#if HECDSA_BIN_CONSTANT_TIME
static void hecdsa_bin_mod_add(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *left,const hecdsa_bin_uint_t *right,const hecdsa_bin_uint_t *mod)
{
    hecdsa_bin_uint_t sum;
    hecdsa_bin_uint_t difference;
    uint64_t borrow=0;
    hecdsa_bin_uint_add(&sum,left,right);
    for(size_t k=0;k<HECDSA_BIN_LIMBS;k++)
    {
        borrow=hct_sub_word(sum.limb[k],mod->limb[k],borrow,&difference.limb[k]);
    }
    uint64_t mask=hconstant_time_mask_u64((uint64_t)(borrow==0));
    hct_mp_select(result->limb,mask,difference.limb,sum.limb,HECDSA_BIN_LIMBS);
    hsecure_zero(&sum,sizeof(sum));
    hsecure_zero(&difference,sizeof(difference));
}
#else
static void hecdsa_bin_mod_add(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *left,const hecdsa_bin_uint_t *right,const hecdsa_bin_uint_t *mod)
{
    hecdsa_bin_uint_add(result,left,right);
    if(hecdsa_bin_uint_cmp(result,mod) >= 0)
    {
        hecdsa_bin_uint_sub(result,result,mod);
    }
}
#endif

/*
 * 模逆,mod为素数,利用费马小定理计算a^(mod-2)。
 */
#if HECDSA_BIN_CONSTANT_TIME
static bool hecdsa_bin_mod_inv(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *value,const hecdsa_bin_uint_t *mod)
{
    hecdsa_bin_uint_t exponent;
    hecdsa_bin_uint_t base;
    hecdsa_bin_uint_t accumulator;
    uint32_t bits = 0;

    if(hecdsa_bin_uint_is_zero(value) || hecdsa_bin_uint_is_zero(mod))
    {
        return false;
    }
    hecdsa_bin_uint_sub_small(&exponent,mod,2);
    base = *value;
    hecdsa_bin_uint_zero(&accumulator);
    accumulator.limb[0] = 1;
    bits = hecdsa_bin_uint_bits(&exponent);
    for(uint32_t i = 0; i < bits; i++)
    {
        hecdsa_bin_uint_t multiplied;
        hecdsa_bin_mod_mul(&multiplied,&accumulator,&base,mod);
        uint64_t condition=hecdsa_bin_uint_bit(&exponent,i)?1u:0u;
        uint64_t mask=hconstant_time_mask_u64(condition);
        hct_mp_select(accumulator.limb,mask,multiplied.limb,accumulator.limb,HECDSA_BIN_LIMBS);
        hsecure_zero(&multiplied,sizeof(multiplied));
        hecdsa_bin_mod_mul(&base,&base,&base,mod);
    }
    *result = accumulator;
    return true;
}
#else
static bool hecdsa_bin_mod_inv(hecdsa_bin_uint_t *result,const hecdsa_bin_uint_t *value,const hecdsa_bin_uint_t *mod)
{
    hecdsa_bin_uint_t exponent;
    hecdsa_bin_uint_t base;
    hecdsa_bin_uint_t accumulator;
    uint32_t bits = 0;

    if(hecdsa_bin_uint_is_zero(value) || hecdsa_bin_uint_is_zero(mod))
    {
        return false;
    }
    hecdsa_bin_uint_sub_small(&exponent,mod,2);
    base = *value;
    hecdsa_bin_uint_zero(&accumulator);
    accumulator.limb[0] = 1;
    bits = hecdsa_bin_uint_bits(&exponent);
    for(uint32_t i = 0; i < bits; i++)
    {
        if(hecdsa_bin_uint_bit(&exponent,i))
        {
            hecdsa_bin_mod_mul(&accumulator,&accumulator,&base,mod);
        }
        hecdsa_bin_mod_mul(&base,&base,&base,mod);
    }
    *result = accumulator;
    return true;
}
#endif

/*
 * 哈希值按n的位长截断(取最左侧位),再模n。
 */
static void hecdsa_bin_hash_to_scalar(hecdsa_bin_uint_t *result,const hecdsa_bin_ctx_t *ctx,const uint8_t *hash,size_t hash_length)
{
    uint8_t buffer[HECDSA_BIN_MAX_BYTES];
    hecdsa_bin_uint_t value;
    size_t copy_length = (hash_length > HECDSA_BIN_MAX_BYTES) ? HECDSA_BIN_MAX_BYTES : hash_length;
    uint32_t total_bits = 0;

    memset(buffer,0,sizeof(buffer));
    if((hash != NULL) && (copy_length != 0))
    {
        memcpy(buffer,hash,copy_length);
    }
    hecdsa_bin_uint_from_bytes(&value,buffer,copy_length);
    total_bits = (uint32_t)copy_length * 8;
    if(total_bits > ctx->nbits)
    {
        hecdsa_bin_uint_rshift(&value,total_bits - ctx->nbits);
    }
    hecdsa_bin_reduce(result,value.limb,HECDSA_BIN_LIMBS,&ctx->n);
}

static bool hecdsa_bin_ctx_init(const hecdsa_bin_curve_t *curve,hecdsa_bin_ctx_t *ctx)
{
    if((curve == NULL) || (ctx == NULL) || (curve->p == NULL) || (curve->a == NULL) || (curve->b == NULL) || (curve->gx == NULL) || (curve->gy == NULL) || (curve->n == NULL))
    {
        return false;
    }
    memset(ctx,0,sizeof(*ctx));
    size_t p_length = curve->bytes + (((curve->m & 7u) == 0) ? 1 : 0);
    if(!hgf2m_field_init(&ctx->field,curve->p,p_length))
    {
        return false;
    }
    if((ctx->field.m != curve->m) || (ctx->field.bytes != curve->bytes))
    {
        return false;
    }
    if(!hgf2m_from_bytes(&ctx->a,&ctx->field,curve->a) || !hgf2m_from_bytes(&ctx->b,&ctx->field,curve->b))
    {
        return false;
    }
    hecdsa_bin_uint_from_bytes(&ctx->n,curve->n,curve->bytes);
    ctx->nbits = hecdsa_bin_uint_bits(&ctx->n);
    if(hecdsa_bin_uint_is_zero(&ctx->n) || (ctx->nbits > ctx->field.m))
    {
        return false;
    }
    return true;
}

static void hecdsa_bin_point_set_infinity(hecdsa_bin_point_t *point)
{
    hgf2m_set_zero(&point->x);
    hgf2m_set_zero(&point->y);
    point->infinity = true;
}

static bool hecdsa_bin_point_from_affine(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *point,const uint8_t *x,const uint8_t *y)
{
    if(!hgf2m_from_bytes(&point->x,&ctx->field,x) || !hgf2m_from_bytes(&point->y,&ctx->field,y))
    {
        return false;
    }
    point->infinity = false;
    return true;
}

static bool hecdsa_bin_point_is_on_curve(const hecdsa_bin_ctx_t *ctx,const hecdsa_bin_point_t *point)
{
    hgf2m_t left;
    hgf2m_t right;
    hgf2m_t temporary;

    if(point->infinity)
    {
        return false;
    }
    hgf2m_sqr(&left,&ctx->field,&point->y);
    hgf2m_mul(&temporary,&ctx->field,&point->x,&point->y);
    hgf2m_add(&left,&left,&temporary);
    hgf2m_sqr(&right,&ctx->field,&point->x);
    hgf2m_mul(&right,&ctx->field,&right,&point->x);
    hgf2m_sqr(&temporary,&ctx->field,&point->x);
    hgf2m_mul(&temporary,&ctx->field,&temporary,&ctx->a);
    hgf2m_add(&right,&right,&temporary);
    hgf2m_add(&right,&right,&ctx->b);
    return hgf2m_equal(&left,&right);
}

#if HECDSA_BIN_CONSTANT_TIME
static void hecdsa_bin_point_select(hecdsa_bin_point_t *result,uint32_t condition,const hecdsa_bin_point_t *if_true,const hecdsa_bin_point_t *if_false)
{
    uint64_t mask=hconstant_time_mask_u64(condition);
    for(size_t i=0;i<HGF2M_MAX_LIMBS;i++)
    {
        result->x.limb[i]=(if_true->x.limb[i]&mask)|(if_false->x.limb[i]&(~mask));
        result->y.limb[i]=(if_true->y.limb[i]&mask)|(if_false->y.limb[i]&(~mask));
    }
    result->infinity=(condition&1u)?if_true->infinity:if_false->infinity;
}
#endif


#if HECDSA_BIN_CONSTANT_TIME
static void hecdsa_bin_point_double(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *result,const hecdsa_bin_point_t *point)
{
    hgf2m_t slope;
    hgf2m_t temporary;
    hgf2m_t x3;
    hgf2m_t y3;
    hecdsa_bin_point_t computed;
    hecdsa_bin_point_t infinity;

    hgf2m_set_zero(&temporary);
    hgf2m_inv(&temporary,&ctx->field,&point->x);
    hgf2m_mul(&temporary,&ctx->field,&point->y,&temporary);
    hgf2m_add(&slope,&point->x,&temporary);
    hgf2m_sqr(&x3,&ctx->field,&slope);
    hgf2m_add(&x3,&x3,&slope);
    hgf2m_add(&x3,&x3,&ctx->a);
    hgf2m_add(&temporary,&point->x,&x3);
    hgf2m_mul(&temporary,&ctx->field,&temporary,&slope);
    hgf2m_add(&temporary,&temporary,&x3);
    hgf2m_add(&y3,&temporary,&point->y);
    computed.x=x3;
    computed.y=y3;
    computed.infinity=false;
    hecdsa_bin_point_set_infinity(&infinity);
    uint32_t condition=((point->infinity?1u:0u)|(hgf2m_is_zero(&point->x)?1u:0u));
    hecdsa_bin_point_select(result,condition,&infinity,&computed);
    hsecure_zero(&slope,sizeof(slope));
    hsecure_zero(&temporary,sizeof(temporary));
    hsecure_zero(&x3,sizeof(x3));
    hsecure_zero(&y3,sizeof(y3));
    hsecure_zero(&computed,sizeof(computed));
    hsecure_zero(&infinity,sizeof(infinity));
}
#else
static void hecdsa_bin_point_double(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *result,const hecdsa_bin_point_t *point)
{
    hgf2m_t slope;
    hgf2m_t temporary;
    hgf2m_t x3;
    hgf2m_t y3;

    if(point->infinity || hgf2m_is_zero(&point->x))
    {
        hecdsa_bin_point_set_infinity(result);
        return;
    }
    if(!hgf2m_inv(&temporary,&ctx->field,&point->x))
    {
        hecdsa_bin_point_set_infinity(result);
        return;
    }
    hgf2m_mul(&temporary,&ctx->field,&point->y,&temporary);
    hgf2m_add(&slope,&point->x,&temporary);
    hgf2m_sqr(&x3,&ctx->field,&slope);
    hgf2m_add(&x3,&x3,&slope);
    hgf2m_add(&x3,&x3,&ctx->a);
    hgf2m_add(&temporary,&point->x,&x3);
    hgf2m_mul(&temporary,&ctx->field,&temporary,&slope);
    hgf2m_add(&temporary,&temporary,&x3);
    hgf2m_add(&y3,&temporary,&point->y);
    result->x = x3;
    result->y = y3;
    result->infinity = false;
}
#endif

#if HECDSA_BIN_CONSTANT_TIME
static void hecdsa_bin_point_add(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *result,const hecdsa_bin_point_t *left,const hecdsa_bin_point_t *right)
{
    hgf2m_t slope;
    hgf2m_t temporary;
    hgf2m_t difference;
    hgf2m_t inverse;
    hgf2m_t x3;
    hgf2m_t y3;
    hecdsa_bin_point_t generic;
    hecdsa_bin_point_t doubled;
    hecdsa_bin_point_t infinity;
    hecdsa_bin_point_t temporary_point;

    hgf2m_add(&difference,&left->x,&right->x);
    hgf2m_add(&temporary,&left->y,&right->y);
    hgf2m_set_zero(&inverse);
    hgf2m_inv(&inverse,&ctx->field,&difference);
    hgf2m_mul(&slope,&ctx->field,&temporary,&inverse);
    hgf2m_sqr(&x3,&ctx->field,&slope);
    hgf2m_add(&x3,&x3,&slope);
    hgf2m_add(&x3,&x3,&ctx->a);
    hgf2m_add(&x3,&x3,&difference);
    hgf2m_add(&temporary,&left->x,&x3);
    hgf2m_mul(&temporary,&ctx->field,&temporary,&slope);
    hgf2m_add(&temporary,&temporary,&x3);
    hgf2m_add(&y3,&temporary,&left->y);
    generic.x=x3;
    generic.y=y3;
    generic.infinity=false;

    uint32_t x_equal=(hgf2m_equal(&left->x,&right->x)?1u:0u);
    uint32_t y_equal=(hgf2m_equal(&left->y,&right->y)?1u:0u);
    uint32_t x_zero=(hgf2m_is_zero(&left->x)?1u:0u);
    uint32_t same=x_equal&y_equal&(x_zero^1u);
    uint32_t opposite=x_equal&((y_equal^1u)|x_zero);
    hecdsa_bin_point_set_infinity(&infinity);
    doubled=infinity;
    if(same)
    {
        hecdsa_bin_point_double(ctx,&doubled,left);
    }
    hecdsa_bin_point_select(&temporary_point,same,&doubled,&generic);
    hecdsa_bin_point_select(&temporary_point,opposite,&infinity,&temporary_point);
    uint32_t left_inf=left->infinity?1u:0u;
    uint32_t right_inf=right->infinity?1u:0u;
    hecdsa_bin_point_select(&temporary_point,left_inf,right,&temporary_point);
    hecdsa_bin_point_select(&temporary_point,right_inf,left,&temporary_point);
    *result=temporary_point;
    hsecure_zero(&slope,sizeof(slope));
    hsecure_zero(&temporary,sizeof(temporary));
    hsecure_zero(&difference,sizeof(difference));
    hsecure_zero(&inverse,sizeof(inverse));
    hsecure_zero(&x3,sizeof(x3));
    hsecure_zero(&y3,sizeof(y3));
    hsecure_zero(&generic,sizeof(generic));
    hsecure_zero(&doubled,sizeof(doubled));
    hsecure_zero(&infinity,sizeof(infinity));
    hsecure_zero(&temporary_point,sizeof(temporary_point));
}
#else
static void hecdsa_bin_point_add(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *result,const hecdsa_bin_point_t *left,const hecdsa_bin_point_t *right)
{
    hgf2m_t slope;
    hgf2m_t temporary;
    hgf2m_t difference;
    hgf2m_t inverse;
    hgf2m_t x3;
    hgf2m_t y3;

    if(left->infinity)
    {
        *result = *right;
        return;
    }
    if(right->infinity)
    {
        *result = *left;
        return;
    }
    if(hgf2m_equal(&left->x,&right->x))
    {
        if(!hgf2m_equal(&left->y,&right->y) || hgf2m_is_zero(&left->x))
        {
            hecdsa_bin_point_set_infinity(result);
            return;
        }
        hecdsa_bin_point_double(ctx,result,left);
        return;
    }
    hgf2m_add(&difference,&left->x,&right->x);
    hgf2m_add(&temporary,&left->y,&right->y);
    if(!hgf2m_inv(&inverse,&ctx->field,&difference))
    {
        hecdsa_bin_point_set_infinity(result);
        return;
    }
    hgf2m_mul(&slope,&ctx->field,&temporary,&inverse);
    hgf2m_sqr(&x3,&ctx->field,&slope);
    hgf2m_add(&x3,&x3,&slope);
    hgf2m_add(&x3,&x3,&ctx->a);
    hgf2m_add(&x3,&x3,&difference);
    hgf2m_add(&temporary,&left->x,&x3);
    hgf2m_mul(&temporary,&ctx->field,&temporary,&slope);
    hgf2m_add(&temporary,&temporary,&x3);
    hgf2m_add(&y3,&temporary,&left->y);
    result->x = x3;
    result->y = y3;
    result->infinity = false;
}
#endif

#if HECDSA_BIN_CONSTANT_TIME
static void hecdsa_bin_point_scalar_mul(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *result,const hecdsa_bin_point_t *point,const uint8_t *scalar,size_t scalar_length)
{
    HCRYPTO_CT_TEST_INC(1);
    hecdsa_bin_point_t accumulator;
    hecdsa_bin_point_t doubled;
    hecdsa_bin_point_t added;
    hecdsa_bin_point_t base = *point;

    hecdsa_bin_point_set_infinity(&accumulator);
    for(size_t bit=scalar_length*8;bit>0;bit--)
    {
        size_t i=bit-1;
        hecdsa_bin_point_double(ctx,&doubled,&accumulator);
        hecdsa_bin_point_add(ctx,&added,&doubled,&base);
        uint32_t condition=(uint32_t)((scalar[scalar_length - 1 - (i / 8)] >> (i % 8)) & 1u);
        hecdsa_bin_point_select(&accumulator,condition,&added,&doubled);
    }
    *result = accumulator;
    hsecure_zero(&doubled,sizeof(doubled));
    hsecure_zero(&added,sizeof(added));
    hsecure_zero(&base,sizeof(base));
}
#else
static void hecdsa_bin_point_scalar_mul(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *result,const hecdsa_bin_point_t *point,const uint8_t *scalar,size_t scalar_length)
{
    hecdsa_bin_point_t accumulator;
    hecdsa_bin_point_t base = *point;

    hecdsa_bin_point_set_infinity(&accumulator);
    for(int i = (int)scalar_length * 8 - 1; i >= 0; i--)
    {
        hecdsa_bin_point_double(ctx,&accumulator,&accumulator);
        if((scalar[scalar_length - 1 - (size_t)(i / 8)] & (uint8_t)(1u << (i % 8))) != 0)
        {
            hecdsa_bin_point_add(ctx,&accumulator,&accumulator,&base);
        }
    }
    *result = accumulator;
}
#endif

static bool hecdsa_bin_point_decompress(const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *point,const uint8_t *public_key)
{
    hgf2m_t x;
    hgf2m_t y;
    hgf2m_t z;
    hgf2m_t temporary;
    hgf2m_t w;

    if((public_key[0] != 0x02) && (public_key[0] != 0x03))
    {
        return false;
    }
    if(!hgf2m_from_bytes(&x,&ctx->field,public_key + 1))
    {
        return false;
    }
    point->x = x;
    point->infinity = false;
    if(hgf2m_is_zero(&x))
    {
        if(!hgf2m_sqrt(&y,&ctx->field,&ctx->b))
        {
            return false;
        }
    }
    else
    {
        if(!hgf2m_inv(&temporary,&ctx->field,&x))
        {
            return false;
        }
        hgf2m_sqr(&temporary,&ctx->field,&temporary);
        hgf2m_mul(&temporary,&ctx->field,&temporary,&ctx->b);
        hgf2m_add(&w,&x,&ctx->a);
        hgf2m_add(&w,&w,&temporary);
        if(!hgf2m_quadratic_solve(&z,&ctx->field,&w))
        {
            return false;
        }
        if(((uint8_t)(hgf2m_is_odd(&z) ? 1u : 0u)) != (public_key[0] & 0x01u))
        {
            hgf2m_set_one(&temporary);
            hgf2m_add(&z,&z,&temporary);
        }
        hgf2m_mul(&y,&ctx->field,&x,&z);
    }
    point->y = y;
    return hecdsa_bin_point_is_on_curve(ctx,point);
}

static bool hecdsa_bin_point_to_compressed(const hecdsa_bin_ctx_t *ctx,uint8_t *public_key,const hecdsa_bin_point_t *point)
{
    hgf2m_t inverse;
    hgf2m_t z;

    if(point->infinity)
    {
        return false;
    }
    public_key[0] = 0x02;
    if(!hgf2m_is_zero(&point->x))
    {
        if(!hgf2m_inv(&inverse,&ctx->field,&point->x))
        {
            return false;
        }
        hgf2m_mul(&z,&ctx->field,&point->y,&inverse);
        if(hgf2m_is_odd(&z))
        {
            public_key[0] = 0x03;
        }
    }
    hgf2m_to_bytes(public_key + 1,&ctx->field,&point->x);
    return true;
}

static bool hecdsa_bin_random_scalar(const hecdsa_bin_curve_t *curve,const hecdsa_bin_ctx_t *ctx,uint8_t *scalar)
{
    uint8_t buffer[HECDSA_BIN_MAX_BYTES];
    uint32_t extra_bits = curve->bytes * 8 - ctx->nbits;

    for(uint32_t retry = 0; retry < HECDSA_BIN_MAX_RETRY; retry++)
    {
        hecdsa_bin_uint_t value;
        if(hgetrandom(buffer,curve->bytes,0) != (hgetrandom_ssize_t)curve->bytes)
        {
            hsecure_zero(buffer,sizeof(buffer));
            return false;
        }
        if(extra_bits != 0)
        {
            uint32_t full_bytes = extra_bits / 8;
            uint32_t remaining_bits = extra_bits % 8;
            if(full_bytes > curve->bytes)
            {
                full_bytes = curve->bytes;
            }
            if(full_bytes != 0)
            {
                memset(buffer,0,full_bytes);
            }
            if((remaining_bits != 0) && (full_bytes < curve->bytes))
            {
                buffer[full_bytes] &= (uint8_t)(0xFFu >> remaining_bits);
            }
        }
        hecdsa_bin_uint_from_bytes(&value,buffer,curve->bytes);
        if(!hecdsa_bin_uint_is_zero(&value) && (hecdsa_bin_uint_cmp(&value,&ctx->n) < 0))
        {
            memcpy(scalar,buffer,curve->bytes);
            hsecure_zero(buffer,sizeof(buffer));
            hsecure_zero(&value,sizeof(value));
            return true;
        }
        hsecure_zero(&value,sizeof(value));
    }
    hsecure_zero(buffer,sizeof(buffer));
    return false;
}

static bool hecdsa_bin_curve_point(const hecdsa_bin_curve_t *curve,const hecdsa_bin_ctx_t *ctx,hecdsa_bin_point_t *point)
{
    if(!hecdsa_bin_point_from_affine(ctx,point,curve->gx,curve->gy))
    {
        return false;
    }
    return hecdsa_bin_point_is_on_curve(ctx,point);
}

size_t hecdsa_bin_private_key_size(const hecdsa_bin_curve_t *curve)
{
    return (curve == NULL) ? 0 : curve->bytes;
}

size_t hecdsa_bin_public_key_size(const hecdsa_bin_curve_t *curve)
{
    return (curve == NULL) ? 0 : curve->bytes + 1;
}

size_t hecdsa_bin_public_decompress_key_size(const hecdsa_bin_curve_t *curve)
{
    return (curve == NULL) ? 0 : curve->bytes * 2;
}

size_t hecdsa_bin_shared_key_size(const hecdsa_bin_curve_t *curve)
{
    return (curve == NULL) ? 0 : curve->bytes;
}

size_t hecdsa_bin_signature_size(const hecdsa_bin_curve_t *curve)
{
    return (curve == NULL) ? 0 : curve->bytes * 2;
}

bool hecdsa_bin_curve_check(const hecdsa_bin_curve_t *curve)
{
    hecdsa_bin_ctx_t ctx;
    hecdsa_bin_point_t generator;
    hecdsa_bin_point_t product;
    hecdsa_bin_point_t cofactor_product;
    uint8_t small_scalar[HECDSA_BIN_MAX_BYTES];

    if(!hecdsa_bin_ctx_init(curve,&ctx))
    {
        return false;
    }
    if(!hecdsa_bin_curve_point(curve,&ctx,&generator))
    {
        return false;
    }
    hecdsa_bin_point_scalar_mul(&ctx,&product,&generator,curve->n,curve->bytes);
    if(!product.infinity)
    {
        return false;
    }
    if(curve->cofactor == 0)
    {
        return false;
    }
    memset(small_scalar,0,sizeof(small_scalar));
    {
        uint32_t cofactor = curve->cofactor;
        for(uint32_t i = 0; i < curve->bytes; i++)
        {
            small_scalar[curve->bytes - 1 - i] = (uint8_t)cofactor;
            cofactor >>= 8;
        }
        if(cofactor != 0)
        {
            return false;
        }
    }
    hecdsa_bin_point_scalar_mul(&ctx,&cofactor_product,&generator,small_scalar,curve->bytes);
    if(cofactor_product.infinity || !hecdsa_bin_point_is_on_curve(&ctx,&cofactor_product))
    {
        return false;
    }
    return true;
}

bool hecdsa_bin_public_key_from_private(const hecdsa_bin_curve_t *curve,uint8_t *public_key,const uint8_t *private_key)
{
    hecdsa_bin_ctx_t ctx;
    hecdsa_bin_uint_t scalar;
    hecdsa_bin_point_t generator;
    hecdsa_bin_point_t product;
    bool ok = false;

    if((curve == NULL) || (public_key == NULL) || (private_key == NULL))
    {
        return false;
    }
    if(!hecdsa_bin_ctx_init(curve,&ctx))
    {
        return false;
    }
    hecdsa_bin_uint_from_bytes(&scalar,private_key,curve->bytes);
    if(!hecdsa_bin_uint_is_zero(&scalar) && (hecdsa_bin_uint_cmp(&scalar,&ctx.n) < 0))
    {
        if(hecdsa_bin_curve_point(curve,&ctx,&generator))
        {
            hecdsa_bin_point_scalar_mul(&ctx,&product,&generator,private_key,curve->bytes);
            if(!product.infinity)
            {
                ok = hecdsa_bin_point_to_compressed(&ctx,public_key,&product);
            }
        }
    }
    hsecure_zero(&scalar,sizeof(scalar));
    return ok;
}

bool hecdsa_bin_keygen(const hecdsa_bin_curve_t *curve,uint8_t *public_key,uint8_t *private_key)
{
    hecdsa_bin_ctx_t ctx;
    uint8_t scalar[HECDSA_BIN_MAX_BYTES];

    if((curve == NULL) || (public_key == NULL) || (private_key == NULL))
    {
        return false;
    }
    if(!hecdsa_bin_ctx_init(curve,&ctx))
    {
        return false;
    }
    memset(scalar,0,sizeof(scalar));
    if(!hecdsa_bin_random_scalar(curve,&ctx,scalar))
    {
        hsecure_zero(scalar,sizeof(scalar));
        return false;
    }
    if(!hecdsa_bin_public_key_from_private(curve,public_key,scalar))
    {
        hsecure_zero(scalar,sizeof(scalar));
        return false;
    }
    memcpy(private_key,scalar,curve->bytes);
    hsecure_zero(scalar,sizeof(scalar));
    return true;
}

bool hecdsa_bin_public_key_decompress(const hecdsa_bin_curve_t *curve,uint8_t *decompressed_key,const uint8_t *public_key)
{
    hecdsa_bin_ctx_t ctx;
    hecdsa_bin_point_t point;

    if((curve == NULL) || (decompressed_key == NULL) || (public_key == NULL))
    {
        return false;
    }
    if(!hecdsa_bin_ctx_init(curve,&ctx))
    {
        return false;
    }
    if(!hecdsa_bin_point_decompress(&ctx,&point,public_key))
    {
        return false;
    }
    hgf2m_to_bytes(decompressed_key,&ctx.field,&point.x);
    hgf2m_to_bytes(decompressed_key + curve->bytes,&ctx.field,&point.y);
    return true;
}

bool hecdsa_bin_ecdh(const hecdsa_bin_curve_t *curve,uint8_t *shared_key,const uint8_t *peer_public_key,const uint8_t *private_key)
{
    hecdsa_bin_ctx_t ctx;
    hecdsa_bin_uint_t scalar;
    hecdsa_bin_point_t peer;
    hecdsa_bin_point_t product;
    hecdsa_bin_point_t order_check;
    bool ok = false;

    if((curve == NULL) || (shared_key == NULL) || (peer_public_key == NULL) || (private_key == NULL))
    {
        return false;
    }
    if(!hecdsa_bin_ctx_init(curve,&ctx))
    {
        return false;
    }
    hecdsa_bin_uint_from_bytes(&scalar,private_key,curve->bytes);
    if(!hecdsa_bin_uint_is_zero(&scalar) && (hecdsa_bin_uint_cmp(&scalar,&ctx.n) < 0))
    {
        if(hecdsa_bin_point_decompress(&ctx,&peer,peer_public_key))
        {
            /*
             * 余因子大于1时校验对端公钥位于n阶子群: nQ必须为无穷远点。
             */
            bool subgroup_ok = true;
            if(curve->cofactor > 1)
            {
                hecdsa_bin_point_scalar_mul(&ctx,&order_check,&peer,curve->n,curve->bytes);
                subgroup_ok = order_check.infinity;
                hsecure_zero(&order_check,sizeof(order_check));
            }
            if(subgroup_ok)
            {
                hecdsa_bin_point_scalar_mul(&ctx,&product,&peer,private_key,curve->bytes);
                if(!product.infinity)
                {
                    hgf2m_to_bytes(shared_key,&ctx.field,&product.x);
                    ok = true;
                }
            }
        }
    }
    if(!ok)
    {
        memset(shared_key,0,curve->bytes);
    }
    hsecure_zero(&scalar,sizeof(scalar));
    return ok;
}

bool hecdsa_bin_sign(const hecdsa_bin_curve_t *curve,const uint8_t *private_key,const uint8_t *hash,size_t hash_length,uint8_t *signature)
{
    hecdsa_bin_ctx_t ctx;
    hecdsa_bin_uint_t private_scalar;
    hecdsa_bin_uint_t ephemeral;
    hecdsa_bin_uint_t e;
    hecdsa_bin_uint_t r;
    hecdsa_bin_uint_t s;
    hecdsa_bin_uint_t temporary;
    hecdsa_bin_uint_t inverse;
    hecdsa_bin_point_t generator;
    hecdsa_bin_point_t product;
    uint8_t ephemeral_bytes[HECDSA_BIN_MAX_BYTES];
    bool ok = false;

    if((curve == NULL) || (private_key == NULL) || (signature == NULL) || ((hash == NULL) && (hash_length != 0)))
    {
        return false;
    }
    if(!hecdsa_bin_ctx_init(curve,&ctx))
    {
        return false;
    }
    hecdsa_bin_uint_from_bytes(&private_scalar,private_key,curve->bytes);
    if(hecdsa_bin_uint_is_zero(&private_scalar) || (hecdsa_bin_uint_cmp(&private_scalar,&ctx.n) >= 0))
    {
        hsecure_zero(&private_scalar,sizeof(private_scalar));
        memset(signature,0,curve->bytes * 2);
        return false;
    }
    if(!hecdsa_bin_curve_point(curve,&ctx,&generator))
    {
        hsecure_zero(&private_scalar,sizeof(private_scalar));
        memset(signature,0,curve->bytes * 2);
        return false;
    }
    hecdsa_bin_hash_to_scalar(&e,&ctx,hash,hash_length);
    memset(ephemeral_bytes,0,sizeof(ephemeral_bytes));
    for(uint32_t retry = 0; retry < HECDSA_BIN_MAX_RETRY; retry++)
    {
        if(!hecdsa_bin_random_scalar(curve,&ctx,ephemeral_bytes))
        {
            break;
        }
        hecdsa_bin_uint_from_bytes(&ephemeral,ephemeral_bytes,curve->bytes);
        hecdsa_bin_point_scalar_mul(&ctx,&product,&generator,ephemeral_bytes,curve->bytes);
        if(product.infinity)
        {
            hsecure_zero(&ephemeral,sizeof(ephemeral));
            continue;
        }
        hecdsa_bin_reduce(&r,product.x.limb,HECDSA_BIN_LIMBS,&ctx.n);
        if(hecdsa_bin_uint_is_zero(&r))
        {
            hsecure_zero(&ephemeral,sizeof(ephemeral));
            continue;
        }
        if(!hecdsa_bin_mod_inv(&inverse,&ephemeral,&ctx.n))
        {
            hsecure_zero(&ephemeral,sizeof(ephemeral));
            continue;
        }
        hecdsa_bin_mod_mul(&temporary,&private_scalar,&r,&ctx.n);
        hecdsa_bin_mod_add(&temporary,&e,&temporary,&ctx.n);
        hecdsa_bin_mod_mul(&s,&inverse,&temporary,&ctx.n);
        if(hecdsa_bin_uint_is_zero(&s))
        {
            hsecure_zero(&ephemeral,sizeof(ephemeral));
            continue;
        }
        hecdsa_bin_uint_to_bytes(signature,curve->bytes,&r);
        hecdsa_bin_uint_to_bytes(signature + curve->bytes,curve->bytes,&s);
        ok = true;
        break;
    }
    hsecure_zero(ephemeral_bytes,sizeof(ephemeral_bytes));
    hsecure_zero(&private_scalar,sizeof(private_scalar));
    hsecure_zero(&ephemeral,sizeof(ephemeral));
    hsecure_zero(&e,sizeof(e));
    hsecure_zero(&r,sizeof(r));
    hsecure_zero(&s,sizeof(s));
    hsecure_zero(&temporary,sizeof(temporary));
    hsecure_zero(&inverse,sizeof(inverse));
    if(!ok)
    {
        memset(signature,0,curve->bytes * 2);
    }
    return ok;
}

bool hecdsa_bin_verify(const hecdsa_bin_curve_t *curve,const uint8_t *public_key,const uint8_t *hash,size_t hash_length,const uint8_t *signature)
{
    hecdsa_bin_ctx_t ctx;
    hecdsa_bin_point_t peer;
    hecdsa_bin_point_t generator;
    hecdsa_bin_point_t left_product;
    hecdsa_bin_point_t right_product;
    hecdsa_bin_point_t sum;
    hecdsa_bin_uint_t r;
    hecdsa_bin_uint_t s;
    hecdsa_bin_uint_t e;
    hecdsa_bin_uint_t inverse;
    hecdsa_bin_uint_t u1;
    hecdsa_bin_uint_t u2;
    hecdsa_bin_uint_t v;
    uint8_t u1_bytes[HECDSA_BIN_MAX_BYTES];
    uint8_t u2_bytes[HECDSA_BIN_MAX_BYTES];
    bool ok = false;

    if((curve == NULL) || (public_key == NULL) || (signature == NULL) || ((hash == NULL) && (hash_length != 0)))
    {
        return false;
    }
    if(!hecdsa_bin_ctx_init(curve,&ctx))
    {
        return false;
    }
    hecdsa_bin_uint_from_bytes(&r,signature,curve->bytes);
    hecdsa_bin_uint_from_bytes(&s,signature + curve->bytes,curve->bytes);
    if(hecdsa_bin_uint_is_zero(&r) || hecdsa_bin_uint_is_zero(&s) || (hecdsa_bin_uint_cmp(&r,&ctx.n) >= 0) || (hecdsa_bin_uint_cmp(&s,&ctx.n) >= 0))
    {
        return false;
    }
    if(!hecdsa_bin_point_decompress(&ctx,&peer,public_key) || !hecdsa_bin_curve_point(curve,&ctx,&generator))
    {
        return false;
    }
    hecdsa_bin_hash_to_scalar(&e,&ctx,hash,hash_length);
    if(!hecdsa_bin_mod_inv(&inverse,&s,&ctx.n))
    {
        return false;
    }
    hecdsa_bin_mod_mul(&u1,&e,&inverse,&ctx.n);
    hecdsa_bin_mod_mul(&u2,&r,&inverse,&ctx.n);
    memset(u1_bytes,0,sizeof(u1_bytes));
    memset(u2_bytes,0,sizeof(u2_bytes));
    hecdsa_bin_uint_to_bytes(u1_bytes,curve->bytes,&u1);
    hecdsa_bin_uint_to_bytes(u2_bytes,curve->bytes,&u2);
    hecdsa_bin_point_scalar_mul(&ctx,&left_product,&generator,u1_bytes,curve->bytes);
    hecdsa_bin_point_scalar_mul(&ctx,&right_product,&peer,u2_bytes,curve->bytes);
    hecdsa_bin_point_add(&ctx,&sum,&left_product,&right_product);
    if(!sum.infinity)
    {
        hecdsa_bin_reduce(&v,sum.x.limb,HECDSA_BIN_LIMBS,&ctx.n);
        ok = (hecdsa_bin_uint_cmp(&v,&r) == 0);
    }
    return ok;
}
