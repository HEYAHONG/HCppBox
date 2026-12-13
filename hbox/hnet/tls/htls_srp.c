/***************************************************************
 * Name:      htls_srp.c
 * Purpose:   实现htls SRP（RFC5054）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls_tls.c包含,不单独编译。 */
#include "htls_internal.h"
#include "htls_srp.h"
#include "../../hcrypto/hsecurezero.h"

/*
 * RFC 5054 Appendix A组参数，g=2。
 */
static const uint8_t htls_srp_1024_p[128]=
{
    0xee,0xaf,0x0a,0xb9,0xad,0xb3,0x8d,0xd6,0x9c,0x33,0xf8,0x0a,0xfa,0x8f,0xc5,0xe8,
    0x60,0x72,0x61,0x87,0x75,0xff,0x3c,0x0b,0x9e,0xa2,0x31,0x4c,0x9c,0x25,0x65,0x76,
    0xd6,0x74,0xdf,0x74,0x96,0xea,0x81,0xd3,0x38,0x3b,0x48,0x13,0xd6,0x92,0xc6,0xe0,
    0xe0,0xd5,0xd8,0xe2,0x50,0xb9,0x8b,0xe4,0x8e,0x49,0x5c,0x1d,0x60,0x89,0xda,0xd1,
    0x5d,0xc7,0xd7,0xb4,0x61,0x54,0xd6,0xb6,0xce,0x8e,0xf4,0xad,0x69,0xb1,0x5d,0x49,
    0x82,0x55,0x9b,0x29,0x7b,0xcf,0x18,0x85,0xc5,0x29,0xf5,0x66,0x66,0x0e,0x57,0xec,
    0x68,0xed,0xbc,0x3c,0x05,0x72,0x6c,0xc0,0x2f,0xd4,0xcb,0xf4,0x97,0x6e,0xaa,0x9a,
    0xfd,0x51,0x38,0xfe,0x83,0x76,0x43,0x5b,0x9f,0xc6,0x1d,0x2f,0xc0,0xeb,0x06,0xe3
};

static const uint8_t htls_srp_1536_p[192]=
{
    0x9d,0xef,0x3c,0xaf,0xb9,0x39,0x27,0x7a,0xb1,0xf1,0x2a,0x86,0x17,0xa4,0x7b,0xbb,
    0xdb,0xa5,0x1d,0xf4,0x99,0xac,0x4c,0x80,0xbe,0xee,0xa9,0x61,0x4b,0x19,0xcc,0x4d,
    0x5f,0x4f,0x5f,0x55,0x6e,0x27,0xcb,0xde,0x51,0xc6,0xa9,0x4b,0xe4,0x60,0x7a,0x29,
    0x15,0x58,0x90,0x3b,0xa0,0xd0,0xf8,0x43,0x80,0xb6,0x55,0xbb,0x9a,0x22,0xe8,0xdc,
    0xdf,0x02,0x8a,0x7c,0xec,0x67,0xf0,0xd0,0x81,0x34,0xb1,0xc8,0xb9,0x79,0x89,0x14,
    0x9b,0x60,0x9e,0x0b,0xe3,0xba,0xb6,0x3d,0x47,0x54,0x83,0x81,0xdb,0xc5,0xb1,0xfc,
    0x76,0x4e,0x3f,0x4b,0x53,0xdd,0x9d,0xa1,0x15,0x8b,0xfd,0x3e,0x2b,0x9c,0x8c,0xf5,
    0x6e,0xdf,0x01,0x95,0x39,0x34,0x96,0x27,0xdb,0x2f,0xd5,0x3d,0x24,0xb7,0xc4,0x86,
    0x65,0x77,0x2e,0x43,0x7d,0x6c,0x7f,0x8c,0xe4,0x42,0x73,0x4a,0xf7,0xcc,0xb7,0xae,
    0x83,0x7c,0x26,0x4a,0xe3,0xa9,0xbe,0xb8,0x7f,0x8a,0x2f,0xe9,0xb8,0xb5,0x29,0x2e,
    0x5a,0x02,0x1f,0xff,0x5e,0x91,0x47,0x9e,0x8c,0xe7,0xa2,0x8c,0x24,0x42,0xc6,0xf3,
    0x15,0x18,0x0f,0x93,0x49,0x9a,0x23,0x4d,0xcf,0x76,0xe3,0xfe,0xd1,0x35,0xf9,0xbb
};

static const uint8_t htls_srp_2048_p[256]=
{
    0xac,0x6b,0xdb,0x41,0x32,0x4a,0x9a,0x9b,0xf1,0x66,0xde,0x5e,0x13,0x89,0x58,0x2f,
    0xaf,0x72,0xb6,0x65,0x19,0x87,0xee,0x07,0xfc,0x31,0x92,0x94,0x3d,0xb5,0x60,0x50,
    0xa3,0x73,0x29,0xcb,0xb4,0xa0,0x99,0xed,0x81,0x93,0xe0,0x75,0x77,0x67,0xa1,0x3d,
    0xd5,0x23,0x12,0xab,0x4b,0x03,0x31,0x0d,0xcd,0x7f,0x48,0xa9,0xda,0x04,0xfd,0x50,
    0xe8,0x08,0x39,0x69,0xed,0xb7,0x67,0xb0,0xcf,0x60,0x95,0x17,0x9a,0x16,0x3a,0xb3,
    0x66,0x1a,0x05,0xfb,0xd5,0xfa,0xaa,0xe8,0x29,0x18,0xa9,0x96,0x2f,0x0b,0x93,0xb8,
    0x55,0xf9,0x79,0x93,0xec,0x97,0x5e,0xea,0xa8,0x0d,0x74,0x0a,0xdb,0xf4,0xff,0x74,
    0x73,0x59,0xd0,0x41,0xd5,0xc3,0x3e,0xa7,0x1d,0x28,0x1e,0x44,0x6b,0x14,0x77,0x3b,
    0xca,0x97,0xb4,0x3a,0x23,0xfb,0x80,0x16,0x76,0xbd,0x20,0x7a,0x43,0x6c,0x64,0x81,
    0xf1,0xd2,0xb9,0x07,0x87,0x17,0x46,0x1a,0x5b,0x9d,0x32,0xe6,0x88,0xf8,0x77,0x48,
    0x54,0x45,0x23,0xb5,0x24,0xb0,0xd5,0x7d,0x5e,0xa7,0x7a,0x27,0x75,0xd2,0xec,0xfa,
    0x03,0x2c,0xfb,0xdb,0xf5,0x2f,0xb3,0x78,0x61,0x60,0x27,0x90,0x04,0xe5,0x7a,0xe6,
    0xaf,0x87,0x4e,0x73,0x03,0xce,0x53,0x29,0x9c,0xcc,0x04,0x1c,0x7b,0xc3,0x08,0xd8,
    0x2a,0x56,0x98,0xf3,0xa8,0xd0,0xc3,0x82,0x71,0xae,0x35,0xf8,0xe9,0xdb,0xfb,0xb6,
    0x94,0xb5,0xc8,0x03,0xd8,0x9f,0x7a,0xe4,0x35,0xde,0x23,0x6d,0x52,0x5f,0x54,0x75,
    0x9b,0x65,0xe3,0x72,0xfc,0xd6,0x8e,0xf2,0x0f,0xa7,0x11,0x1f,0x9e,0x4a,0xff,0x73
};

bool htls_srp_group_get(uint16_t bits,const uint8_t **modulus,size_t *modulus_length)
{
    if((modulus==NULL) || (modulus_length==NULL))
    {
        return false;
    }
    switch(bits)
    {
    case 1024:
        *modulus=htls_srp_1024_p;
        *modulus_length=sizeof(htls_srp_1024_p);
        return true;
    case 1536:
        *modulus=htls_srp_1536_p;
        *modulus_length=sizeof(htls_srp_1536_p);
        return true;
    case 2048:
        *modulus=htls_srp_2048_p;
        *modulus_length=sizeof(htls_srp_2048_p);
        return true;
    default:
        break;
    }
    return false;
}

bool htls_srp_group_identify(const uint8_t *modulus,size_t modulus_length,uint16_t *bits)
{
    if((modulus==NULL) || (bits==NULL))
    {
        return false;
    }
    if((modulus_length==sizeof(htls_srp_1024_p)) && (memcmp(modulus,htls_srp_1024_p,modulus_length)==0))
    {
        *bits=1024;
        return true;
    }
    if((modulus_length==sizeof(htls_srp_1536_p)) && (memcmp(modulus,htls_srp_1536_p,modulus_length)==0))
    {
        *bits=1536;
        return true;
    }
    if((modulus_length==sizeof(htls_srp_2048_p)) && (memcmp(modulus,htls_srp_2048_p,modulus_length)==0))
    {
        *bits=2048;
        return true;
    }
    return false;
}

static htls_srp_state_t *htls_srp_state_get(htls_context_t *context,bool create)
{
    if(context==NULL)
    {
        return NULL;
    }
    if((context->srp_state==NULL) && create)
    {
        context->srp_state=(htls_srp_state_t *)hmalloc(sizeof(htls_srp_state_t));
        if(context->srp_state!=NULL)
        {
            memset(context->srp_state,0,sizeof(*context->srp_state));
        }
    }
    return context->srp_state;
}

static bool htls_srp_state_setup(htls_context_t *context,uint16_t bits)
{
    const uint8_t *modulus=NULL;
    size_t modulus_length=0;
    if(!htls_srp_group_get(bits,&modulus,&modulus_length))
    {
        return false;
    }
    htls_srp_state_t *state=htls_srp_state_get(context,true);
    if(state==NULL)
    {
        return false;
    }
    hsecure_zero(state,sizeof(*state));
    state->bits=bits;
    memcpy(state->modulus,modulus,modulus_length);
    state->modulus_length=modulus_length;
    state->generator[0]=2;
    state->generator_length=1;
    return true;
}

static bool htls_srp_pad(uint8_t *output,size_t output_length,const uint8_t *input,size_t input_length)
{
    if((output==NULL) || (input==NULL) || (input_length>output_length))
    {
        return false;
    }
    memset(output,0,output_length);
    memcpy(output+output_length-input_length,input,input_length);
    return true;
}

static bool htls_srp_hash_x(const char *username,const char *password,
                            const uint8_t *salt,size_t salt_length,uint8_t output[20])
{
    if((username==NULL) || (password==NULL) || ((salt==NULL) && (salt_length>0)))
    {
        return false;
    }
    size_t username_length=strlen(username);
    size_t password_length=strlen(password);
    hsha1_context_t sha1;
    uint8_t inner[20];
    if(hsha1_starts(&sha1)!=0)
    {
        return false;
    }
    if((username_length>0) && (hsha1_update(&sha1,(const uint8_t *)username,username_length)!=0))
    {
        return false;
    }
    if(hsha1_update(&sha1,(const uint8_t *)":",1)!=0)
    {
        return false;
    }
    if((password_length>0) && (hsha1_update(&sha1,(const uint8_t *)password,password_length)!=0))
    {
        return false;
    }
    if(hsha1_finish(&sha1,inner)!=0)
    {
        return false;
    }
    if(hsha1_starts(&sha1)!=0)
    {
        return false;
    }
    if((salt_length>0) && (hsha1_update(&sha1,salt,salt_length)!=0))
    {
        return false;
    }
    if(hsha1_update(&sha1,inner,sizeof(inner))!=0)
    {
        return false;
    }
    hsecure_zero(inner,sizeof(inner));
    return hsha1_finish(&sha1,output)==0;
}

static bool htls_srp_hash_k(const htls_srp_state_t *state,uint8_t output[20])
{
    uint8_t padded_generator[HTLS_SRP_MAX_MODULUS];
    if((state==NULL) || (state->modulus_length==0) || (state->modulus_length>sizeof(padded_generator))
            || !htls_srp_pad(padded_generator,state->modulus_length,state->generator,state->generator_length))
    {
        return false;
    }
    hsha1_context_t sha1;
    bool ok=(hsha1_starts(&sha1)==0)
            && (hsha1_update(&sha1,state->modulus,state->modulus_length)==0)
            && (hsha1_update(&sha1,padded_generator,state->modulus_length)==0);
    memset(padded_generator,0,sizeof(padded_generator));
    return ok && (hsha1_finish(&sha1,output)==0);
}

static bool htls_srp_hash_u(const htls_srp_state_t *state,
                            const uint8_t *a,size_t a_length,
                            const uint8_t *b,size_t b_length,uint8_t output[20])
{
    if((state==NULL) || (a==NULL) || (b==NULL))
    {
        return false;
    }
    uint8_t padded_a[HTLS_SRP_MAX_MODULUS];
    uint8_t padded_b[HTLS_SRP_MAX_MODULUS];
    if((state->modulus_length==0) || (state->modulus_length>sizeof(padded_a))
            || !htls_srp_pad(padded_a,state->modulus_length,a,a_length)
            || !htls_srp_pad(padded_b,state->modulus_length,b,b_length))
    {
        return false;
    }
    hsha1_context_t sha1;
    bool ok=(hsha1_starts(&sha1)==0)
            && (hsha1_update(&sha1,padded_a,state->modulus_length)==0)
            && (hsha1_update(&sha1,padded_b,state->modulus_length)==0);
    memset(padded_a,0,sizeof(padded_a));
    memset(padded_b,0,sizeof(padded_b));
    return ok && (hsha1_finish(&sha1,output)==0);
}

static bool htls_srp_bn_load(huint4096_t *number,const uint8_t *bytes,size_t length)
{
    if((number==NULL) || (bytes==NULL) || (length==0) || (length>sizeof(number->val)))
    {
        return false;
    }
    huint4096_load_be(number,bytes,length);
    return true;
}

static bool htls_srp_bn_load_2048(huint2048_t *number,const uint8_t *bytes,size_t length)
{
    if((number==NULL) || (bytes==NULL) || (length==0) || (length>sizeof(number->val)))
    {
        return false;
    }
    huint2048_load_be(number,bytes,length);
    return true;
}

static bool htls_srp_mod_mul(uint8_t *output,size_t output_length,
                             const uint8_t *left,size_t left_length,
                             const uint8_t *right,size_t right_length,
                             const uint8_t *modulus,size_t modulus_length)
{
    if((output==NULL) || (modulus==NULL) || (output_length<modulus_length))
    {
        return false;
    }
    memset(output,0,output_length);
    if(modulus_length<=128)
    {
        huint2048_t a,b,n,product,reduced,quotient;
        if(!htls_srp_bn_load_2048(&a,left,left_length) || !htls_srp_bn_load_2048(&b,right,right_length)
                || !htls_srp_bn_load_2048(&n,modulus,modulus_length))
        {
            return false;
        }
        huint2048_mul_with_stack(&product,&a,&b);
        huint2048_div_with_stack(&reduced,&quotient,&product,&n);
        huint2048_store_be(&reduced,output,output_length);
        return true;
    }
    huint4096_t a,b,n,product,reduced,quotient;
    if(!htls_srp_bn_load(&a,left,left_length) || !htls_srp_bn_load(&b,right,right_length)
            || !htls_srp_bn_load(&n,modulus,modulus_length))
    {
        return false;
    }
    huint4096_mul_with_stack(&product,&a,&b);
    huint4096_div_with_stack(&reduced,&quotient,&product,&n);
    huint4096_store_be(&reduced,output,output_length);
    return true;
}

static bool htls_srp_mod_add(uint8_t *output,size_t output_length,
                             const uint8_t *left,size_t left_length,
                             const uint8_t *right,size_t right_length,
                             const uint8_t *modulus,size_t modulus_length)
{
    if((output==NULL) || (modulus==NULL) || (output_length<modulus_length))
    {
        return false;
    }
    memset(output,0,output_length);
    huint4096_t a,b,n,sum;
    if(!htls_srp_bn_load(&a,left,left_length) || !htls_srp_bn_load(&b,right,right_length)
            || !htls_srp_bn_load(&n,modulus,modulus_length))
    {
        return false;
    }
    huint4096_add(&sum,&a,&b);
    if(huint4096_compare(&sum,&n)>=0)
    {
        huint4096_t reduced;
        huint4096_sub(&reduced,&sum,&n);
        if(huint4096_compare(&reduced,&n)>=0)
        {
            huint4096_sub(&sum,&reduced,&n);
        }
        else
        {
            huint4096_copy(&sum,&reduced);
        }
    }
    huint4096_store_be(&sum,output,output_length);
    return true;
}

static bool htls_srp_mod_sub(uint8_t *output,size_t output_length,
                             const uint8_t *left,size_t left_length,
                             const uint8_t *right,size_t right_length,
                             const uint8_t *modulus,size_t modulus_length)
{
    if((output==NULL) || (modulus==NULL) || (output_length<modulus_length))
    {
        return false;
    }
    memset(output,0,output_length);
    huint4096_t a,b,n,difference,sum;
    if(!htls_srp_bn_load(&a,left,left_length) || !htls_srp_bn_load(&b,right,right_length)
            || !htls_srp_bn_load(&n,modulus,modulus_length))
    {
        return false;
    }
    if(huint4096_compare(&a,&b)>=0)
    {
        huint4096_sub(&difference,&a,&b);
    }
    else
    {
        huint4096_add(&sum,&a,&n);
        huint4096_sub(&difference,&sum,&b);
    }
    huint4096_store_be(&difference,output,output_length);
    return true;
}

/*
 * Barrett模约减。
 *
 * 对固定的模数n（k位），预计算
 * mu=floor(2^(2k)/n)。对任意x<n^2，先计算q=floor(x*mu/2^(2k))，
 * 则x-q*n < 2n，再执行少量条件减法即可得到x mod n。
 *
 * 与逐位长除法相比，Barrett约减把每次模乘的开销从O(k^2)位操作
 * 降低到两次乘法，2048位模幂的耗时可下降数倍。
 */
static bool htls_srp_barrett_mu(huint8192_t *mu,const huint8192_t *modulus,size_t modulus_bits)
{
    if((mu==NULL) || (modulus==NULL) || (modulus_bits==0)
            || (modulus_bits>HUINT8192_BITS_COUNT/4) || huint8192_t_is_zero(modulus))
    {
        return false;
    }
    huint8192_t numerator,remainder,quotient;
    huint8192_load_uint32(&numerator,1);
    huint8192_left_shift(&numerator,&numerator,2*modulus_bits);
    huint8192_div_with_stack(&remainder,&quotient,&numerator,modulus);
    huint8192_copy(mu,&quotient);
    hsecure_zero(&numerator,sizeof(numerator));
    hsecure_zero(&remainder,sizeof(remainder));
    hsecure_zero(&quotient,sizeof(quotient));
    return true;
}

static void htls_srp_barrett_reduce(huint8192_t *result,const huint8192_t *value,
                                    const huint8192_t *modulus,const huint8192_t *mu,
                                    size_t modulus_bits)
{
    huint8192_t quotient,multiple,reduced,difference;
    huint8192_mul_with_stack(&quotient,value,mu);
    huint8192_right_shift(&quotient,&quotient,2*modulus_bits);
    huint8192_mul_with_stack(&multiple,&quotient,modulus);
    huint8192_sub(&reduced,value,&multiple);
    /*
     * Barrett约减的误差不超过2n，条件减法最多执行两次；这里保留
     * 少量余量并限制循环次数，避免异常输入导致长时间循环。
     */
    for(size_t i=0; (i<4) && (huint8192_compare(&reduced,modulus)>=0); i++)
    {
        huint8192_sub(&difference,&reduced,modulus);
        huint8192_copy(&reduced,&difference);
    }
    huint8192_copy(result,&reduced);
    hsecure_zero(&quotient,sizeof(quotient));
    hsecure_zero(&multiple,sizeof(multiple));
    hsecure_zero(&reduced,sizeof(reduced));
    hsecure_zero(&difference,sizeof(difference));
}

static bool htls_srp_mod_pow(uint8_t *output,size_t output_length,
                             const uint8_t *base,size_t base_length,
                             const uint8_t *exponent,size_t exponent_length,
                             const uint8_t *modulus,size_t modulus_length)
{
    if((output==NULL) || (base==NULL) || (exponent==NULL) || (modulus==NULL)
            || (base_length==0) || (base_length>sizeof(huint8192_t)) || (exponent_length==0)
            || (modulus_length==0) || (modulus_length>HTLS_SRP_MAX_MODULUS)
            || (exponent_length>sizeof(huint8192_t)) || (output_length<modulus_length))
    {
        return false;
    }
    memset(output,0,output_length);
    huint8192_t b,e,n,mu,result,base_power,product,reduced;
    huint8192_load_be(&b,base,base_length);
    huint8192_load_be(&e,exponent,exponent_length);
    huint8192_load_be(&n,modulus,modulus_length);
    size_t modulus_bits=HUINT8192_BITS_COUNT-huint8192_clz(&n);
    if(!htls_srp_barrett_mu(&mu,&n,modulus_bits))
    {
        return false;
    }
    huint8192_load_uint32(&result,1);
    huint8192_copy(&base_power,&b);
    if(huint8192_compare(&base_power,&n)>=0)
    {
        htls_srp_barrett_reduce(&reduced,&base_power,&n,&mu,modulus_bits);
        huint8192_copy(&base_power,&reduced);
    }
    size_t exponent_bits=HUINT8192_BITS_COUNT-huint8192_clz(&e);
    for(size_t i=0; i<exponent_bits; i++)
    {
        if(huint8192_bit(&e,i))
        {
            huint8192_mul_with_stack(&product,&result,&base_power);
            htls_srp_barrett_reduce(&reduced,&product,&n,&mu,modulus_bits);
            huint8192_copy(&result,&reduced);
        }
        huint8192_mul_with_stack(&product,&base_power,&base_power);
        htls_srp_barrett_reduce(&reduced,&product,&n,&mu,modulus_bits);
        huint8192_copy(&base_power,&reduced);
    }
    huint8192_store_be(&result,output,output_length);
    hsecure_zero(&b,sizeof(b));
    hsecure_zero(&e,sizeof(e));
    hsecure_zero(&n,sizeof(n));
    hsecure_zero(&mu,sizeof(mu));
    hsecure_zero(&result,sizeof(result));
    hsecure_zero(&base_power,sizeof(base_power));
    hsecure_zero(&product,sizeof(product));
    hsecure_zero(&reduced,sizeof(reduced));
    return true;
}

static bool htls_srp_is_zero(const uint8_t *value,size_t length)
{
    uint8_t combined=0;
    for(size_t i=0; i<length; i++)
    {
        combined|=value[i];
    }
    return combined==0;
}

static bool htls_srp_less_than(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    size_t index=0;
    while((index<left_length) && (left[index]==0))
    {
        index++;
    }
    size_t left_effective=left_length-index;
    if(left_effective<right_length)
    {
        return true;
    }
    if(left_effective>right_length)
    {
        return false;
    }
    return memcmp(left+index,right,right_length)<0;
}

static size_t htls_srp_minimal(const uint8_t *value,size_t length,uint8_t *output,size_t capacity)
{
    size_t offset=0;
    while((offset<length) && (value[offset]==0))
    {
        offset++;
    }
    size_t result_length=length-offset;
    if(result_length==0)
    {
        if(capacity>0)
        {
            output[0]=0;
            return 1;
        }
        return 0;
    }
    if(result_length>capacity)
    {
        return 0;
    }
    memcpy(output,value+offset,result_length);
    return result_length;
}

static bool htls_srp_private_key(htls_context_t *context,uint8_t *private_key,size_t length)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    if((context!=NULL) && (context->srp_test_private_length>0))
    {
        if(context->srp_test_private_length!=length)
        {
            return false;
        }
        memcpy(private_key,context->srp_test_private,length);
        return true;
    }
#endif
    htls_random(context,private_key,length);
    /* 保证私钥非0。 */
    private_key[length-1]|=1;
    return true;
}

static bool htls_srp_store_premaster(htls_context_t *context,const uint8_t *secret,size_t secret_length)
{
    if((context==NULL) || (secret==NULL) || (secret_length==0))
    {
        return false;
    }
    if(htls_srp_is_zero(secret,secret_length))
    {
        return false;
    }
    size_t length=htls_srp_minimal(secret,secret_length,context->premaster_secret,sizeof(context->premaster_secret));
    if(length==0)
    {
        return false;
    }
    context->premaster_length=length;
    return true;
}

bool htls_srp_server_set_username(htls_context_t *context,const uint8_t *username,size_t username_length)
{
    if((context==NULL) || (username==NULL) || (username_length==0) || (username_length>255))
    {
        return false;
    }
    for(size_t i=0; i<username_length; i++)
    {
        if(username[i]==0)
        {
            return false;
        }
    }
    htls_srp_verifier_callback_t callback=context->htls_tls_config.srp_verifier_callback;
    if(callback==NULL)
    {
        return false;
    }
    uint16_t bits=context->htls_tls_config.srp_group_bits;
    if(bits==0)
    {
        bits=HTLS_SRP_DEFAULT_BITS;
    }
    if(!htls_srp_state_setup(context,bits))
    {
        return false;
    }
    htls_srp_state_t *state=context->srp_state;
    memcpy(state->username,username,username_length);
    state->username[username_length]='\0';
    state->username_length=username_length;
    const uint8_t *salt=NULL;
    const uint8_t *verifier=NULL;
    size_t salt_length=0;
    size_t verifier_length=0;
    if(!callback(context->htls_tls_config.srp_verifier_usr,(const char *)state->username,
                 &salt,&salt_length,&verifier,&verifier_length))
    {
        return false;
    }
    if((salt_length>255) || (salt_length==0) || (salt==NULL)
            || (verifier==NULL) || (verifier_length==0)
            || (verifier_length>state->modulus_length)
            || htls_srp_is_zero(verifier,verifier_length)
            || !htls_srp_less_than(verifier,verifier_length,state->modulus,state->modulus_length))
    {
        return false;
    }
    memcpy(state->salt,salt,salt_length);
    state->salt_length=salt_length;
    memcpy(state->verifier,verifier,verifier_length);
    state->verifier_length=verifier_length;
    return true;
}

bool htls_srp_server_generate(htls_context_t *context,uint8_t *params,size_t capacity,size_t *params_length)
{
    if((context==NULL) || (params==NULL) || (params_length==NULL))
    {
        return false;
    }
    htls_srp_state_t *state=context->srp_state;
    if((state==NULL) || (state->modulus_length==0) || (state->verifier_length==0))
    {
        return false;
    }
    state->private_key_length=32;
    if(!htls_srp_private_key(context,state->private_key,state->private_key_length))
    {
        return false;
    }
    uint8_t k[20];
    uint8_t gb[HTLS_SRP_MAX_MODULUS];
    uint8_t kv[HTLS_SRP_MAX_MODULUS];
    if(!htls_srp_hash_k(state,k)
            || !htls_srp_mod_pow(gb,state->modulus_length,state->generator,state->generator_length,
                                 state->private_key,state->private_key_length,state->modulus,state->modulus_length)
            || !htls_srp_mod_mul(kv,state->modulus_length,k,sizeof(k),state->verifier,state->verifier_length,
                                 state->modulus,state->modulus_length)
            || !htls_srp_mod_add(state->public_key,state->modulus_length,kv,state->modulus_length,gb,state->modulus_length,
                                 state->modulus,state->modulus_length))
    {
        hsecure_zero(k,sizeof(k));
        hsecure_zero(gb,sizeof(gb));
        hsecure_zero(kv,sizeof(kv));
        return false;
    }
    hsecure_zero(k,sizeof(k));
    hsecure_zero(gb,sizeof(gb));
    hsecure_zero(kv,sizeof(kv));
    state->public_key_length=state->modulus_length;
    if(htls_srp_is_zero(state->public_key,state->public_key_length))
    {
        return false;
    }
    if((state->salt_length>255) || ((2+state->modulus_length+2+1+1+state->salt_length+2+state->public_key_length)>capacity))
    {
        return false;
    }
    size_t offset=0;
    params[offset++]=(uint8_t)(state->modulus_length>>8);
    params[offset++]=(uint8_t)state->modulus_length;
    memcpy(params+offset,state->modulus,state->modulus_length);
    offset+=state->modulus_length;
    params[offset++]=0;
    params[offset++]=1;
    params[offset++]=2;
    params[offset++]=(uint8_t)state->salt_length;
    memcpy(params+offset,state->salt,state->salt_length);
    offset+=state->salt_length;
    params[offset++]=(uint8_t)(state->public_key_length>>8);
    params[offset++]=(uint8_t)state->public_key_length;
    memcpy(params+offset,state->public_key,state->public_key_length);
    offset+=state->public_key_length;
    if(offset>sizeof(state->params))
    {
        return false;
    }
    memcpy(state->params,params,offset);
    state->params_length=offset;
    *params_length=offset;
    return true;
}

bool htls_srp_server_compute(htls_context_t *context,const uint8_t *peer_public,size_t peer_public_length)
{
    if((context==NULL) || (peer_public==NULL) || (peer_public_length==0))
    {
        return false;
    }
    htls_srp_state_t *state=context->srp_state;
    if((state==NULL) || (state->modulus_length==0) || (state->private_key_length==0)
            || (state->public_key_length==0) || (state->verifier_length==0)
            || (peer_public_length>state->modulus_length)
            || htls_srp_is_zero(peer_public,peer_public_length)
            || !htls_srp_less_than(peer_public,peer_public_length,state->modulus,state->modulus_length))
    {
        return false;
    }
    memcpy(state->peer_public,peer_public,peer_public_length);
    state->peer_public_length=peer_public_length;
    uint8_t u[20];
    uint8_t vu[HTLS_SRP_MAX_MODULUS];
    uint8_t avu[HTLS_SRP_MAX_MODULUS];
    uint8_t secret[HTLS_SRP_MAX_MODULUS];
    if(!htls_srp_hash_u(state,peer_public,peer_public_length,state->public_key,state->public_key_length,u)
            || !htls_srp_mod_pow(vu,state->modulus_length,state->verifier,state->verifier_length,
                                 u,sizeof(u),state->modulus,state->modulus_length)
            || !htls_srp_mod_mul(avu,state->modulus_length,peer_public,peer_public_length,vu,state->modulus_length,
                                 state->modulus,state->modulus_length)
            || htls_srp_is_zero(avu,state->modulus_length)
            || !htls_srp_mod_pow(secret,state->modulus_length,avu,state->modulus_length,
                                 state->private_key,state->private_key_length,state->modulus,state->modulus_length))
    {
        hsecure_zero(u,sizeof(u));
        hsecure_zero(vu,sizeof(vu));
        hsecure_zero(avu,sizeof(avu));
        hsecure_zero(secret,sizeof(secret));
        return false;
    }
    bool ok=htls_srp_store_premaster(context,secret,state->modulus_length);
    hsecure_zero(u,sizeof(u));
    hsecure_zero(vu,sizeof(vu));
    hsecure_zero(avu,sizeof(avu));
    hsecure_zero(secret,sizeof(secret));
    return ok;
}

bool htls_srp_client_compute(htls_context_t *context,const uint8_t *modulus,size_t modulus_length,
                             const uint8_t *generator,size_t generator_length,
                             const uint8_t *salt,size_t salt_length,
                             const uint8_t *server_public,size_t server_public_length)
{
    if((context==NULL) || (modulus==NULL) || (generator==NULL) || (salt==NULL) || (server_public==NULL))
    {
        return false;
    }
    uint16_t bits=0;
    if(!htls_srp_group_identify(modulus,modulus_length,&bits)
            || (generator_length!=1) || (generator[0]!=2)
            || (salt_length==0) || (salt_length>255) || (server_public_length==0) || (server_public_length>modulus_length))
    {
        return false;
    }
    if(!htls_srp_state_setup(context,bits))
    {
        return false;
    }
    htls_srp_state_t *state=context->srp_state;
    const char *username=context->htls_tls_config.srp_username;
    const char *password=context->htls_tls_config.srp_password;
    if((username==NULL) || (password==NULL)
            || (strlen(username)==0) || (strlen(username)>255))
    {
        return false;
    }
    if(htls_srp_is_zero(server_public,server_public_length)
            || !htls_srp_less_than(server_public,server_public_length,modulus,modulus_length))
    {
        return false;
    }
    memcpy(state->salt,salt,salt_length);
    state->salt_length=salt_length;
    memcpy(state->peer_public,server_public,server_public_length);
    state->peer_public_length=server_public_length;
    state->private_key_length=32;
    if(!htls_srp_private_key(context,state->private_key,state->private_key_length)
            || !htls_srp_mod_pow(state->public_key,state->modulus_length,state->generator,state->generator_length,
                                 state->private_key,state->private_key_length,state->modulus,state->modulus_length))
    {
        return false;
    }
    state->public_key_length=state->modulus_length;
    if(htls_srp_is_zero(state->public_key,state->public_key_length))
    {
        return false;
    }
    uint8_t x[20];
    uint8_t k[20];
    uint8_t u[20];
    uint8_t gx[HTLS_SRP_MAX_MODULUS];
    uint8_t kgx[HTLS_SRP_MAX_MODULUS];
    uint8_t base[HTLS_SRP_MAX_MODULUS];
    uint8_t ux[512];
    uint8_t exponent[512];
    uint8_t secret[HTLS_SRP_MAX_MODULUS];
    bool ok=false;
    huint4096_t ua,xa,ux_bn,aa,exponent_bn;
    do
    {
        if(!htls_srp_hash_x(username,password,salt,salt_length,x)
                || !htls_srp_hash_k(state,k)
                || !htls_srp_hash_u(state,state->public_key,state->public_key_length,
                                    server_public,server_public_length,u)
                || !htls_srp_mod_pow(gx,state->modulus_length,state->generator,state->generator_length,
                                     x,sizeof(x),state->modulus,state->modulus_length)
                || !htls_srp_mod_mul(kgx,state->modulus_length,k,sizeof(k),gx,state->modulus_length,
                                     state->modulus,state->modulus_length))
        {
            break;
        }
        if(!htls_srp_mod_sub(base,state->modulus_length,server_public,server_public_length,kgx,state->modulus_length,
                             state->modulus,state->modulus_length)
                || htls_srp_is_zero(base,state->modulus_length))
        {
            break;
        }
        /* exponent = a + u*x。 */
        if(!htls_srp_bn_load(&ua,u,sizeof(u)) || !htls_srp_bn_load(&xa,x,sizeof(x))
                || !htls_srp_bn_load(&aa,state->private_key,state->private_key_length))
        {
            break;
        }
        huint4096_mul_with_stack(&ux_bn,&ua,&xa);
        huint4096_add(&exponent_bn,&ux_bn,&aa);
        huint4096_store_be(&exponent_bn,exponent,sizeof(exponent));
        size_t exponent_offset=0;
        while((exponent_offset<sizeof(exponent)) && (exponent[exponent_offset]==0))
        {
            exponent_offset++;
        }
        if(exponent_offset==sizeof(exponent))
        {
            break;
        }
        if(!htls_srp_mod_pow(secret,state->modulus_length,base,state->modulus_length,
                             exponent+exponent_offset,sizeof(exponent)-exponent_offset,
                             state->modulus,state->modulus_length))
        {
            break;
        }
        ok=htls_srp_store_premaster(context,secret,state->modulus_length);
    } while(0);
    hsecure_zero(x,sizeof(x));
    hsecure_zero(k,sizeof(k));
    hsecure_zero(u,sizeof(u));
    hsecure_zero(gx,sizeof(gx));
    hsecure_zero(kgx,sizeof(kgx));
    hsecure_zero(base,sizeof(base));
    hsecure_zero(ux,sizeof(ux));
    hsecure_zero(exponent,sizeof(exponent));
    hsecure_zero(secret,sizeof(secret));
    hsecure_zero(&ua,sizeof(ua));
    hsecure_zero(&xa,sizeof(xa));
    hsecure_zero(&ux_bn,sizeof(ux_bn));
    hsecure_zero(&aa,sizeof(aa));
    hsecure_zero(&exponent_bn,sizeof(exponent_bn));
    return ok;
}

bool htls_srp_client_public(const htls_context_t *context,const uint8_t **public_key,size_t *public_key_length)
{
    if((context==NULL) || (context->srp_state==NULL) || (public_key==NULL) || (public_key_length==NULL)
            || (context->srp_state->public_key_length==0))
    {
        return false;
    }
    *public_key=context->srp_state->public_key;
    *public_key_length=context->srp_state->public_key_length;
    return true;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
void htls_internal_test_set_srp_private(htls_context_t *context,const uint8_t *private_key,size_t length)
{
    if(context==NULL)
    {
        return;
    }
    if((private_key==NULL) || (length==0) || (length>sizeof(context->srp_test_private)))
    {
        context->srp_test_private_length=0;
        return;
    }
    memcpy(context->srp_test_private,private_key,length);
    context->srp_test_private_length=length;
}
#endif

int htls_srp_create_verifier(const char *username,const char *password,
                             const uint8_t *salt,size_t salt_length,uint16_t bits,
                             uint8_t *verifier,size_t verifier_size,size_t *verifier_length)
{
    if((username==NULL) || (password==NULL) || (verifier==NULL) || (verifier_length==NULL)
            || (strlen(username)==0) || (strlen(username)>255)
            || ((salt==NULL) && (salt_length>0))
            || (bits==0) || (salt_length>255))
    {
        return -1;
    }
    const uint8_t *modulus=NULL;
    size_t modulus_length=0;
    if(!htls_srp_group_get(bits,&modulus,&modulus_length))
    {
        return -1;
    }
    uint8_t x[20];
    uint8_t v[HTLS_SRP_MAX_MODULUS];
    if(!htls_srp_hash_x(username,password,salt,salt_length,x)
            || !htls_srp_mod_pow(v,modulus_length,(const uint8_t *)"\x02",1,x,sizeof(x),
                                 modulus,modulus_length))
    {
        hsecure_zero(x,sizeof(x));
        return -1;
    }
    size_t length=htls_srp_minimal(v,modulus_length,verifier,verifier_size);
    hsecure_zero(x,sizeof(x));
    hsecure_zero(v,sizeof(v));
    if(length==0)
    {
        return -1;
    }
    *verifier_length=length;
    return 0;
}
