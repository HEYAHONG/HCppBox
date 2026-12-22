/***************************************************************
 * Name:      hgf2m.c
 * Purpose:   实现GF(2^m)有限域运算接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hgf2m.h"
#include "hconstanttime.h"
#include "string.h"

/*
 * 元素采用64位字、低位在前的内部表示,允许的有效位数为m。
 * 乘法采用移位异或,约减时利用约减多项式除x^m外仅含少量非零项的特性。
 */

static uint32_t hgf2m_limb_count(uint32_t m)
{
    return (m + 63) / 64;
}

static bool hgf2m_polynomial_bit(const uint8_t *p,size_t p_length,uint32_t bit)
{
    size_t index = p_length - 1 - (size_t)(bit / 8);
    return (p[index] & (uint8_t)(1u << (bit % 8))) != 0;
}

bool hgf2m_field_init(hgf2m_field_t *field,const uint8_t *p,size_t p_length)
{
    size_t first = 0;
    uint32_t top_bits = 0;
    uint32_t m = 0;
    uint32_t terms = 0;
    uint8_t top = 0;

    if((field == NULL) || (p == NULL) || (p_length == 0) || (p_length > HGF2M_MAX_BYTES))
    {
        return false;
    }
    while((first < p_length) && (p[first] == 0))
    {
        first++;
    }
    if(first == p_length)
    {
        return false;
    }
    top = p[first];
    while(top != 0)
    {
        top >>= 1;
        top_bits++;
    }
    m = (uint32_t)((p_length - first - 1) * 8) + top_bits - 1;
    {
        uint32_t bytes = (m + 7) / 8;
        if((m < 2) || !((p_length == bytes) || (((m & 7u) == 0) && (p_length == bytes + 1))))
        {
            return false;
        }
    }
    if((p[p_length - 1] & 0x01u) == 0)
    {
        return false;
    }
    for(uint32_t i = 0; i < m; i++)
    {
        if(hgf2m_polynomial_bit(p,p_length,i))
        {
            if(terms >= HGF2M_MAX_TERMS)
            {
                return false;
            }
            field->terms[terms] = i;
            terms++;
        }
    }
    if(terms == 0)
    {
        return false;
    }
    field->m = m;
    field->bytes = (m + 7) / 8;
    field->nterms = terms;
    return true;
}

bool hgf2m_from_bytes(hgf2m_t *result,const hgf2m_field_t *field,const uint8_t *bytes)
{
    uint32_t extra_bits = 0;
    size_t i = 0;

    if((result == NULL) || (field == NULL) || (bytes == NULL) || (field->m == 0) || (field->m > HGF2M_MAX_BYTES * 8))
    {
        return false;
    }
    extra_bits = field->bytes * 8 - field->m;
    if((extra_bits != 0) && ((bytes[0] >> (8 - extra_bits)) != 0))
    {
        return false;
    }
    for(i = 0; i < HGF2M_MAX_LIMBS; i++)
    {
        result->limb[i] = 0;
    }
    for(i = 0; i < field->bytes; i++)
    {
        result->limb[i / 8] |= ((uint64_t)bytes[field->bytes - 1 - i]) << ((i % 8) * 8);
    }
    return true;
}

void hgf2m_to_bytes(uint8_t *bytes,const hgf2m_field_t *field,const hgf2m_t *value)
{
    size_t i = 0;

    if((bytes == NULL) || (field == NULL) || (value == NULL))
    {
        return;
    }
    for(i = 0; i < field->bytes; i++)
    {
        bytes[field->bytes - 1 - i] = (uint8_t)(value->limb[i / 8] >> ((i % 8) * 8));
    }
}

void hgf2m_set_zero(hgf2m_t *result)
{
    size_t i = 0;

    if(result == NULL)
    {
        return;
    }
    for(i = 0; i < HGF2M_MAX_LIMBS; i++)
    {
        result->limb[i] = 0;
    }
}

void hgf2m_set_one(hgf2m_t *result)
{
    if(result == NULL)
    {
        return;
    }
    hgf2m_set_zero(result);
    result->limb[0] = 1;
}

#if HECDSA_BIN_CONSTANT_TIME
bool hgf2m_is_zero(const hgf2m_t *value)
{
    if(value == NULL)
    {
        return true;
    }
    uint64_t aggregate=0;
    for(size_t i=0;i<HGF2M_MAX_LIMBS;i++)
    {
        aggregate|=value->limb[i];
    }
    return hconstant_time_is_zero_u64(aggregate)!=0;
}
#if HCRYPTO_ENABLE_INTERNAL_TEST_API
bool hgf2m_internal_test_constant_time_path(void)
{
    return true;
}
#endif
#else
bool hgf2m_is_zero(const hgf2m_t *value)
{
    size_t i = 0;

    if(value == NULL)
    {
        return true;
    }
    for(i = 0; i < HGF2M_MAX_LIMBS; i++)
    {
        if(value->limb[i] != 0)
        {
            return false;
        }
    }
    return true;
}
#if HCRYPTO_ENABLE_INTERNAL_TEST_API
bool hgf2m_internal_test_constant_time_path(void)
{
    return false;
}
#endif
#endif

bool hgf2m_is_one(const hgf2m_t *value)
{
    size_t i = 0;

    if(value == NULL)
    {
        return false;
    }
    if(value->limb[0] != 1)
    {
        return false;
    }
    for(i = 1; i < HGF2M_MAX_LIMBS; i++)
    {
        if(value->limb[i] != 0)
        {
            return false;
        }
    }
    return true;
}

bool hgf2m_is_odd(const hgf2m_t *value)
{
    if(value == NULL)
    {
        return false;
    }
    return (value->limb[0] & 1u) != 0;
}

#if HECDSA_BIN_CONSTANT_TIME
bool hgf2m_equal(const hgf2m_t *left,const hgf2m_t *right)
{
    if((left == NULL) || (right == NULL))
    {
        return false;
    }
    uint64_t aggregate=0;
    for(size_t i=0;i<HGF2M_MAX_LIMBS;i++)
    {
        aggregate|=(left->limb[i]^right->limb[i]);
    }
    return hconstant_time_is_zero_u64(aggregate)!=0;
}
#else
bool hgf2m_equal(const hgf2m_t *left,const hgf2m_t *right)
{
    size_t i = 0;

    if((left == NULL) || (right == NULL))
    {
        return false;
    }
    for(i = 0; i < HGF2M_MAX_LIMBS; i++)
    {
        if(left->limb[i] != right->limb[i])
        {
            return false;
        }
    }
    return true;
}
#endif

void hgf2m_add(hgf2m_t *result,const hgf2m_t *left,const hgf2m_t *right)
{
    size_t i = 0;

    if((result == NULL) || (left == NULL) || (right == NULL))
    {
        return;
    }
    for(i = 0; i < HGF2M_MAX_LIMBS; i++)
    {
        result->limb[i] = left->limb[i] ^ right->limb[i];
    }
}

/*
 * result ^= value << shift,result至少有limbs+shift/64+1个字。
 */
static void hgf2m_xor_shifted(uint64_t *result,const uint64_t *value,uint32_t limbs,uint32_t shift)
{
    uint32_t word = shift / 64;
    uint32_t bits = shift % 64;
    uint32_t i = 0;

    if(bits == 0)
    {
        for(i = 0; i < limbs; i++)
        {
            result[word + i] ^= value[i];
        }
    }
    else
    {
        for(i = 0; i < limbs; i++)
        {
            result[word + i] ^= value[i] << bits;
            result[word + i + 1] ^= value[i] >> (64 - bits);
        }
    }
}

#if HECDSA_BIN_CONSTANT_TIME
static void hgf2m_reduce(const hgf2m_field_t *field,uint64_t *value)
{
    int low=(int)field->m;
    for(int i=2*(int)field->m-2;i>=low;i--)
    {
        uint64_t mask=(uint64_t)0-((value[i/64]>>(i%64))&1u);
        uint32_t base=(uint32_t)(i-low);
        value[i/64]^=mask&((uint64_t)1<<(i%64));
        for(uint32_t t=0;t<field->nterms;t++)
        {
            uint32_t position=base+field->terms[t];
            value[position/64]^=mask&((uint64_t)1<<(position%64));
        }
    }
}
#else
static void hgf2m_reduce(const hgf2m_field_t *field,uint64_t *value)
{
    int high = -1;
    int low = (int)field->m;

    for(int i = (int)(2 * HGF2M_MAX_LIMBS) - 1; i >= 0; i--)
    {
        if(value[i] != 0)
        {
            uint64_t word = value[i];
            int bits = 0;
            while(word != 0)
            {
                word >>= 1;
                bits++;
            }
            high = i * 64 + bits - 1;
            break;
        }
    }
    for(int i = high; i >= low; i--)
    {
        if((value[i / 64] & ((uint64_t)1 << (i % 64))) != 0)
        {
            uint32_t base = 0;
            value[i / 64] ^= (uint64_t)1 << (i % 64);
            base = (uint32_t)(i - low);
            for(uint32_t t = 0; t < field->nterms; t++)
            {
                uint32_t position = base + field->terms[t];
                value[position / 64] ^= (uint64_t)1 << (position % 64);
            }
        }
    }
}
#endif

#if HECDSA_BIN_CONSTANT_TIME
void hgf2m_mul(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *left,const hgf2m_t *right)
{
    uint64_t product[2 * HGF2M_MAX_LIMBS];
    uint32_t limbs = 0;

    if((result == NULL) || (field == NULL) || (left == NULL) || (right == NULL))
    {
        return;
    }
    memset(product,0,sizeof(product));
    limbs = hgf2m_limb_count(field->m);
    for(uint32_t i = 0; i < limbs; i++)
    {
        uint64_t word = left->limb[i];
        for(uint32_t j = 0; j < 64; j++)
        {
            uint64_t mask=(uint64_t)0-((word>>j)&1u);
            uint32_t shift=i*64+j;
            uint32_t word_index=shift/64;
            uint32_t bits=shift%64;
            if(bits==0)
            {
                for(uint32_t k=0;k<limbs;k++)
                {
                    product[word_index+k]^=(right->limb[k]&mask);
                }
            }
            else
            {
                for(uint32_t k=0;k<limbs;k++)
                {
                    product[word_index+k]^=((right->limb[k]<<bits)&mask);
                    product[word_index+k+1]^=((right->limb[k]>>(64-bits))&mask);
                }
            }
        }
    }
    hgf2m_reduce(field,product);
    hgf2m_set_zero(result);
    for(uint32_t i = 0; i < limbs; i++)
    {
        result->limb[i] = product[i];
    }
}
#else
void hgf2m_mul(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *left,const hgf2m_t *right)
{
    uint64_t product[2 * HGF2M_MAX_LIMBS];
    uint32_t limbs = 0;

    if((result == NULL) || (field == NULL) || (left == NULL) || (right == NULL))
    {
        return;
    }
    memset(product,0,sizeof(product));
    limbs = hgf2m_limb_count(field->m);
    for(uint32_t i = 0; i < limbs; i++)
    {
        uint64_t word = left->limb[i];
        for(uint32_t j = 0; j < 64; j++)
        {
            if((word & ((uint64_t)1 << j)) != 0)
            {
                hgf2m_xor_shifted(product,right->limb,limbs,i * 64 + j);
            }
        }
    }
    hgf2m_reduce(field,product);
    hgf2m_set_zero(result);
    for(uint32_t i = 0; i < limbs; i++)
    {
        result->limb[i] = product[i];
    }
}
#endif

void hgf2m_sqr(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value)
{
    hgf2m_mul(result,field,value,value);
}

static int hgf2m_poly_degree(const uint64_t *value,uint32_t limbs)
{
    int i = (int)limbs - 1;

    for(; i >= 0; i--)
    {
        if(value[i] != 0)
        {
            uint64_t word = value[i];
            int degree = 0;
            while(word != 0)
            {
                word >>= 1;
                degree++;
            }
            return i * 64 + degree - 1;
        }
    }
    return -1;
}

static bool hgf2m_poly_is_one(const uint64_t *value)
{
    size_t i = 0;

    if(value[0] != 1)
    {
        return false;
    }
    for(i = 1; i < 2 * HGF2M_MAX_LIMBS; i++)
    {
        if(value[i] != 0)
        {
            return false;
        }
    }
    return true;
}

bool hgf2m_inv(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value)
{
    uint64_t u[2 * HGF2M_MAX_LIMBS];
    uint64_t v[2 * HGF2M_MAX_LIMBS];
    uint64_t g1[2 * HGF2M_MAX_LIMBS];
    uint64_t g2[2 * HGF2M_MAX_LIMBS];
    uint32_t limbs = 0;

    if((result == NULL) || (field == NULL) || (value == NULL) || hgf2m_is_zero(value))
    {
        return false;
    }
    limbs = hgf2m_limb_count(field->m);
    memset(u,0,sizeof(u));
    memset(v,0,sizeof(v));
    memset(g1,0,sizeof(g1));
    memset(g2,0,sizeof(g2));
    for(uint32_t i = 0; i < limbs; i++)
    {
        u[i] = value->limb[i];
    }
    v[field->m / 64] |= (uint64_t)1 << (field->m % 64);
    for(uint32_t i = 0; i < field->nterms; i++)
    {
        v[field->terms[i] / 64] |= (uint64_t)1 << (field->terms[i] % 64);
    }
    g1[0] = 1;
    while(!hgf2m_poly_is_one(u))
    {
        int du = hgf2m_poly_degree(u,2 * HGF2M_MAX_LIMBS);
        int dv = hgf2m_poly_degree(v,2 * HGF2M_MAX_LIMBS);
        if(du < dv)
        {
            uint64_t tmp[2 * HGF2M_MAX_LIMBS];
            memcpy(tmp,u,sizeof(tmp));
            memcpy(u,v,sizeof(u));
            memcpy(v,tmp,sizeof(v));
            memcpy(tmp,g1,sizeof(tmp));
            memcpy(g1,g2,sizeof(g1));
            memcpy(g2,tmp,sizeof(g2));
            int d = du;
            du = dv;
            dv = d;
        }
        hgf2m_xor_shifted(u,v,limbs,(uint32_t)(du - dv));
        hgf2m_xor_shifted(g1,g2,limbs,(uint32_t)(du - dv));
        if(hgf2m_poly_degree(g1,2 * HGF2M_MAX_LIMBS) >= (int)field->m)
        {
            hgf2m_reduce(field,g1);
        }
    }
    hgf2m_set_zero(result);
    for(uint32_t i = 0; i < limbs; i++)
    {
        result->limb[i] = g1[i];
    }
    return true;
}

bool hgf2m_sqrt(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value)
{
    hgf2m_t root;
    hgf2m_t check;

    if((result == NULL) || (field == NULL) || (value == NULL))
    {
        return false;
    }
    root = *value;
    for(uint32_t i = 1; i < field->m; i++)
    {
        hgf2m_sqr(&root,field,&root);
    }
    hgf2m_sqr(&check,field,&root);
    if(!hgf2m_equal(&check,value))
    {
        return false;
    }
    *result = root;
    return true;
}

/*
 * 求迹为1的单项式rho=x^k,利用Newton恒等式由约减多项式系数计算Tr(x^k)。
 */
static bool hgf2m_trace_one_monomial(const hgf2m_field_t *field,hgf2m_t *rho)
{
    uint8_t sums[HGF2M_MAX_BYTES * 8];
    memset(sums,0,sizeof(sums));
    memset(rho,0,sizeof(*rho));
    for(uint32_t k = 1; k < field->m; k++)
    {
        uint8_t value = 0;
        for(uint32_t i = 0; i < field->nterms; i++)
        {
            uint32_t term = field->terms[i];
            if(term == 0)
            {
                continue;
            }
            uint32_t j = field->m - term;
            if(j == k)
            {
                value ^= (uint8_t)(k & 1u);
            }
            else if(j < k)
            {
                value ^= sums[k - j];
            }
        }
        sums[k] = value;
        if(value != 0)
        {
            rho->limb[k / 64] |= (uint64_t)1 << (k % 64);
            return true;
        }
    }
    return false;
}

bool hgf2m_quadratic_solve(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value)
{
    hgf2m_t trace;
    hgf2m_t check;

    if((result == NULL) || (field == NULL) || (value == NULL))
    {
        return false;
    }
    if((field->m & 1u) == 0)
    {
        hgf2m_t rho;
        hgf2m_t z;
        hgf2m_t w;
        hgf2m_t w2;
        hgf2m_t temporary;

        if(!hgf2m_trace_one_monomial(field,&rho))
        {
            return false;
        }
        hgf2m_set_zero(&z);
        w = rho;
        for(uint32_t i = 1; i < field->m; i++)
        {
            hgf2m_sqr(&z,field,&z);
            hgf2m_sqr(&w2,field,&w);
            hgf2m_mul(&temporary,field,&w2,value);
            hgf2m_add(&z,&z,&temporary);
            hgf2m_add(&w,&w2,&rho);
        }
        hgf2m_sqr(&check,field,&z);
        hgf2m_add(&check,&check,&z);
        if(!hgf2m_equal(&check,value))
        {
            return false;
        }
        *result = z;
        return true;
    }
    trace = *value;
    *result = *value;
    for(uint32_t i = 1; i <= (field->m - 1) / 2; i++)
    {
        hgf2m_sqr(&trace,field,&trace);
        hgf2m_sqr(&trace,field,&trace);
        hgf2m_add(result,result,&trace);
    }
    hgf2m_sqr(&check,field,result);
    hgf2m_add(&check,&check,result);
    if(!hgf2m_equal(&check,value))
    {
        return false;
    }
    return true;
}
