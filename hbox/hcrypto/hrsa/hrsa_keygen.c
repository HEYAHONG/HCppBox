/***************************************************************
 * Name:      hrsa_keygen.c
 * Purpose:   实现RSA密钥生成与CRT运算
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "../hrsa.h"
#include "../hsecurezero.h"
#include "hdefaults.h"

#ifndef HRSA_KEYGEN_MAX_ATTEMPTS
#define HRSA_KEYGEN_MAX_ATTEMPTS 100000
#endif // HRSA_KEYGEN_MAX_ATTEMPTS

#ifndef HRSA_KEYGEN_MR_ROUNDS
#define HRSA_KEYGEN_MR_ROUNDS 8
#endif // HRSA_KEYGEN_MR_ROUNDS

#define HRSA_KEYGEN_MAX_BYTES (4128/8)
#define HRSA_KEYGEN_MAX_PRIME_BYTES (HRSA_KEYGEN_MAX_BYTES/2)


static bool hrsa_keygen_bytes_mod_small(const uint8_t *bytes,size_t bytes_length,uint32_t mod,uint32_t *remainder)
{
    if((bytes == NULL) || (mod == 0) || (remainder == NULL))
    {
        return false;
    }
    uint32_t current = 0;
    for(size_t i = 0; i < bytes_length; i++)
    {
        current = (current * 256 + bytes[i]) % mod;
    }
    *remainder = current;
    return true;
}

static bool hrsa_crt_encipher_internal(const uint8_t *input,size_t input_length,const hrsa_crt_key_t *key,uint8_t *output,size_t output_length,huint4128_t *scratch,huint4128_t *state)
{
#define crt_p (scratch[0])
#define crt_q (scratch[1])
#define crt_dp (scratch[2])
#define crt_dq (scratch[3])
#define crt_qinv (scratch[4])
#define crt_message (scratch[5])
#define crt_message_p (scratch[6])
#define crt_message_q (scratch[7])
#define crt_m1 (scratch[8])
#define crt_m2 (scratch[9])
#define crt_m2_mod_p (scratch[6])
#define crt_diff (scratch[10])
#define crt_temp (scratch[11])
#define crt_product (scratch[11])
#define crt_remainder (scratch[12])
#define crt_quotient (scratch[13])
#define crt_h (scratch[12])
#define crt_hq (scratch[10])
#define crt_result (scratch[8])
#define crt_div_state1 (scratch[14])
#define crt_div_state2 (scratch[15])


    if((input == NULL) || (key == NULL) || (output == NULL) || (output_length > HRSA_KEYGEN_MAX_BYTES))
    {
        return false;
    }
    huint4128_load_be(&crt_p,key->p,key->p_length);
    huint4128_load_be(&crt_q,key->q,key->q_length);
    huint4128_load_be(&crt_dp,key->dp,key->dp_length);
    huint4128_load_be(&crt_dq,key->dq,key->dq_length);
    huint4128_load_be(&crt_qinv,key->qinv,key->qinv_length);
    huint4128_load_be(&crt_message,input,input_length);

    huint4128_div(&crt_message_p,&crt_div_state1,&crt_div_state2,&crt_quotient,&crt_message,&crt_p);
    huint4128_div(&crt_message_q,&crt_div_state1,&crt_div_state2,&crt_quotient,&crt_message,&crt_q);
    if(state!=NULL)
    {
        huint4128_power_mod(&state[0],&state[1],&state[2],&state[3],&crt_m1,&crt_message_p,&crt_dp,&crt_p);
    }
    else
    {
        huint4128_power_mod_with_stack(&crt_m1,&crt_message_p,&crt_dp,&crt_p);
    }
    if(state!=NULL)
    {
        huint4128_power_mod(&state[0],&state[1],&state[2],&state[3],&crt_m2,&crt_message_q,&crt_dq,&crt_q);
    }
    else
    {
        huint4128_power_mod_with_stack(&crt_m2,&crt_message_q,&crt_dq,&crt_q);
    }

    huint4128_div(&crt_m2_mod_p,&crt_div_state1,&crt_div_state2,&crt_quotient,&crt_m2,&crt_p);
    if(huint4128_compare(&crt_m1,&crt_m2_mod_p) >= 0)
    {
        huint4128_sub(&crt_diff,&crt_m1,&crt_m2_mod_p);
    }
    else
    {
        huint4128_sub(&crt_temp,&crt_p,&crt_m2_mod_p);
        huint4128_add(&crt_diff,&crt_m1,&crt_temp);
    }
    huint4128_mul(&crt_div_state1,&crt_product,&crt_diff,&crt_qinv);
    huint4128_div(&crt_remainder,&crt_div_state1,&crt_div_state2,&crt_quotient,&crt_product,&crt_p);
    huint4128_copy(&crt_h,&crt_remainder);
    huint4128_mul(&crt_div_state1,&crt_hq,&crt_h,&crt_q);
    huint4128_add(&crt_result,&crt_m2,&crt_hq);
    huint4128_store_be(&crt_result,output,output_length);
    return true;
}

#undef crt_p
#undef crt_q
#undef crt_dp
#undef crt_dq
#undef crt_qinv
#undef crt_message
#undef crt_message_p
#undef crt_message_q
#undef crt_m1
#undef crt_m2
#undef crt_m2_mod_p
#undef crt_diff
#undef crt_temp
#undef crt_product
#undef crt_remainder
#undef crt_quotient
#undef crt_h
#undef crt_hq
#undef crt_result
#undef crt_div_state1
#undef crt_div_state2
#undef crt_p
#undef crt_q
#undef crt_dp
#undef crt_dq
#undef crt_qinv
#undef crt_message
#undef crt_message_p
#undef crt_message_q
#undef crt_m1
#undef crt_m2
#undef crt_m2_mod_p
#undef crt_diff
#undef crt_temp
#undef crt_product
#undef crt_remainder
#undef crt_quotient
#undef crt_h
#undef crt_hq
#undef crt_result
#undef crt_div_state1
#undef crt_div_state2

static uint32_t hrsa_keygen_small_inverse(uint32_t value,uint32_t modulus)
{
    int64_t t = 0;
    int64_t new_t = 1;
    int64_t r = modulus;
    int64_t new_r = value;
    while(new_r != 0)
    {
        int64_t q = r / new_r;
        int64_t tmp = t - q * new_t;
        t = new_t;
        new_t = tmp;
        tmp = r - q * new_r;
        r = new_r;
        new_r = tmp;
    }
    if(r != 1)
    {
        return 0;
    }
    if(t < 0)
    {
        t += modulus;
    }
    return (uint32_t)t;
}

#define HRSA_KEYGEN_IMPLEMENT(bits,wbits) \
static bool hrsa##bits##_is_prime(hrsa##bits##_keygen_context_t *ctx,const huint##wbits##_t *number) \
{ \
    huint##wbits##_t *tmp = ctx->tmp; \
    huint##wbits##_load_uint32(&tmp[4],1); \
    huint##wbits##_sub(&tmp[0],number,&tmp[4]); \
    size_t s = huint##wbits##_ctz(&tmp[0]); \
    huint##wbits##_copy(&tmp[1],&tmp[0]); \
    huint##wbits##_right_shift(&tmp[1],&tmp[1],s); \
    for(unsigned int round = 0; round < HRSA_KEYGEN_MR_ROUNDS; round++) \
    { \
        uint32_t base = 0; \
        if(hgetrandom(&base,sizeof(base),0) != (hgetrandom_ssize_t)sizeof(base)) \
        { \
            return false; \
        } \
        base = 2 + (base % 0xFFFFFFFD); \
        huint##wbits##_load_uint32(&tmp[3],base); \
        huint##wbits##_power_mod(&tmp[8],&tmp[9],&tmp[10],&tmp[11],&tmp[2],&tmp[3],&tmp[1],number); \
        if((huint##wbits##_compare(&tmp[2],&tmp[4]) == 0) || (huint##wbits##_compare(&tmp[2],&tmp[0]) == 0)) \
        { \
            continue; \
        } \
        bool passed = false; \
        for(size_t i = 1; i < s; i++) \
        { \
            huint##wbits##_mul(&tmp[12],&tmp[5],&tmp[2],&tmp[2]); \
            huint##wbits##_div(&tmp[6],&tmp[13],&tmp[14],&tmp[7],&tmp[5],number); \
            huint##wbits##_copy(&tmp[2],&tmp[6]); \
            if(huint##wbits##_compare(&tmp[2],&tmp[0]) == 0) \
            { \
                passed = true; \
                break; \
            } \
            if(huint##wbits##_compare(&tmp[2],&tmp[4]) == 0) \
            { \
                return false; \
            } \
        } \
        if(!passed) \
        { \
            return false; \
        } \
    } \
    return true; \
} \
static bool hrsa##bits##_generate_prime(hrsa##bits##_keygen_context_t *ctx,size_t prime_bits,huint##wbits##_t *prime) \
{ \
    static const uint32_t small_primes[] = \
    { \
        3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61,67,71,73, \
        79,83,89,97,101,103,107,109,113,127,131,137,139,149,151,157, \
        163,167,173,179,181,191,193,197,199,211,223,227,229,233,239, \
        241,251,257,263,269,271,277,281,283,293,307,311,313,317,331, \
        337,347,349,353,359,367,373,379,383,389,397,401,409,419,421, \
        431,433,439,443,449,457,461,463,467,479,487,491,499,503,509, \
        521,523,541,547,557,563,569,571,577,587,593,599,601,607,613, \
        617,619,631,641,643,647,653,659,661,673,677,683,691,701,709, \
        719,727,733,739,743,751,757,761,769,773,787,797,809,811,821, \
        823,827,829,839,853,857,859,863,877,881,883,887,907,911,919, \
        929,937,941,947,953,967,971,977,983,991,997 \
    }; \
    size_t bytes_length = prime_bits/8; \
    if((bytes_length == 0) || (bytes_length > HRSA_KEYGEN_MAX_PRIME_BYTES)) \
    { \
        return false; \
    } \
    uint8_t bytes[HRSA_KEYGEN_MAX_PRIME_BYTES]; \
    bool generated = false; \
    for(size_t attempt = 0; attempt < HRSA_KEYGEN_MAX_ATTEMPTS; attempt++) \
    { \
        if(hgetrandom(bytes,bytes_length,0) != (hgetrandom_ssize_t)bytes_length) \
        { \
            break; \
        } \
        bytes[0] |= 0xC0; \
        bytes[bytes_length-1] |= 0x01; \
        bool divisible = false; \
        for(size_t i = 0; i < sizeof(small_primes)/sizeof(small_primes[0]); i++) \
        { \
            uint32_t remainder = 0; \
            if(hrsa_keygen_bytes_mod_small(bytes,bytes_length,small_primes[i],&remainder) && (remainder == 0)) \
            { \
                divisible = true; \
                break; \
            } \
        } \
        if(divisible) \
        { \
            continue; \
        } \
        huint##wbits##_load_be(prime,bytes,bytes_length); \
        if(hrsa##bits##_is_prime(ctx,prime)) \
        { \
            generated = true; \
            break; \
        } \
    } \
    hsecure_zero(bytes,sizeof(bytes)); \
    return generated; \
} \
static bool hrsa##bits##_inverse_exponent(hrsa##bits##_keygen_context_t *ctx,const huint##wbits##_t *exponent,const huint##wbits##_t *modulus,huint##wbits##_t *result) \
{ \
    huint##wbits##_t *tmp = ctx->tmp; \
    uint8_t buffer[HRSA_KEYGEN_MAX_BYTES]; \
    huint##wbits##_store_be((huint##wbits##_t *)modulus,buffer,sizeof(buffer)); \
    uint32_t modulus_mod_exponent = 0; \
    uint32_t exponent_value = (uint32_t)exponent->val[0]; \
    if((exponent_value == 0) || !hrsa_keygen_bytes_mod_small(buffer,sizeof(buffer),exponent_value,&modulus_mod_exponent)) \
    { \
        return false; \
    } \
    uint32_t inverse = hrsa_keygen_small_inverse(modulus_mod_exponent,exponent_value); \
    if(inverse == 0) \
    { \
        return false; \
    } \
    uint32_t k = (exponent_value - inverse) % exponent_value; \
    huint##wbits##_load_uint32(&tmp[4],k); \
    huint##wbits##_mul(&tmp[8],&tmp[5],modulus,&tmp[4]); \
    huint##wbits##_add(&tmp[5],&tmp[5],&tmp[0]); \
    huint##wbits##_div(&tmp[9],&tmp[6],&tmp[7],result,&tmp[5],exponent); \
    return huint##wbits##_t_is_zero(&tmp[9]); \
} \
bool hrsa##bits##_private_key_crt_is_ok(const hrsa##bits##_private_key_crt_t *key) \
{ \
    if(key == NULL) \
    { \
        return false; \
    } \
    if(huint##bits##_t_is_zero(&key->n) || huint##bits##_t_is_zero(&key->e) || huint##bits##_t_is_zero(&key->d) \
            || huint##bits##_t_is_zero(&key->p) || huint##bits##_t_is_zero(&key->q) \
            || huint##bits##_t_is_zero(&key->dp) || huint##bits##_t_is_zero(&key->dq) || huint##bits##_t_is_zero(&key->qinv)) \
    { \
        return false; \
    } \
    huint##bits##_t product; \
    huint##bits##_mul_with_stack(&product,&key->p,&key->q); \
    return huint##bits##_compare(&product,&key->n) == 0; \
} \
bool hrsa##bits##_keygen_with_exponent(hrsa##bits##_keygen_context_t *ctx,hrsa##bits##_public_key_t *public_key,hrsa##bits##_private_key_t *private_key,hrsa##bits##_private_key_crt_t *private_key_crt,uint32_t exponent) \
{ \
    if((ctx == NULL) || ((public_key == NULL) && (private_key == NULL) && (private_key_crt == NULL))) \
    { \
        return false; \
    } \
    huint##wbits##_t *p = &ctx->p; \
    huint##wbits##_t *q = &ctx->q; \
    huint##wbits##_t *n = &ctx->n; \
    huint##wbits##_t *e = &ctx->e; \
    huint##wbits##_t *d = &ctx->d; \
    huint##wbits##_t *dp = &ctx->dp; \
    huint##wbits##_t *dq = &ctx->dq; \
    huint##wbits##_t *qinv = &ctx->qinv; \
    huint##wbits##_t *tmp = ctx->tmp; \
    uint8_t buffer[HRSA_KEYGEN_MAX_BYTES]; \
    size_t n_length = sizeof(huint##bits##_t); \
    size_t prime_length = n_length/2; \
    bool ret = false; \
    huint##wbits##_load_uint32(&tmp[0],1); \
    huint##wbits##_load_uint32(e,exponent); \
    for(size_t attempt = 0; attempt < 16; attempt++) \
    { \
        if(!hrsa##bits##_generate_prime(ctx,bits/2,p)) goto exit; \
        do \
        { \
            if(!hrsa##bits##_generate_prime(ctx,bits/2,q)) goto exit; \
        } \
        while(huint##wbits##_compare(p,q) == 0); \
        huint##wbits##_load_uint32(&tmp[0],1); \
        huint##wbits##_mul(&tmp[12],n,p,q); \
        huint##wbits##_sub(&tmp[1],p,&tmp[0]); \
        huint##wbits##_sub(&tmp[2],q,&tmp[0]); \
        huint##wbits##_mul(&tmp[12],&tmp[3],&tmp[1],&tmp[2]); \
        if(!hrsa##bits##_inverse_exponent(ctx,e,&tmp[3],d)) continue; \
        huint##wbits##_div(dp,&tmp[5],&tmp[6],&tmp[7],d,&tmp[1]); \
        huint##wbits##_div(dq,&tmp[5],&tmp[6],&tmp[7],d,&tmp[2]); \
        huint##wbits##_div(&tmp[8],&tmp[5],&tmp[6],&tmp[7],q,p); \
        huint##wbits##_sub(&tmp[9],&tmp[1],&tmp[0]); \
        huint##wbits##_copy(&tmp[13],&tmp[8]); \
        huint##wbits##_power_mod(&tmp[8],&tmp[10],&tmp[11],&tmp[12],qinv,&tmp[13],&tmp[9],p); \
        if(public_key != NULL) \
        { \
            huint##wbits##_store_be(n,buffer,n_length); \
            huint##bits##_load_be(&public_key->n,buffer,n_length); \
            huint##wbits##_store_be(e,buffer,sizeof(uint32_t)); \
            huint##bits##_load_be(&public_key->e,buffer,sizeof(uint32_t)); \
        } \
        if(private_key != NULL) \
        { \
            huint##wbits##_store_be(n,buffer,n_length); \
            huint##bits##_load_be(&private_key->n,buffer,n_length); \
            huint##wbits##_store_be(d,buffer,n_length); \
            huint##bits##_load_be(&private_key->d,buffer,n_length); \
        } \
        if(private_key_crt != NULL) \
        { \
            memset(private_key_crt,0,sizeof(*private_key_crt)); \
            huint##wbits##_store_be(n,buffer,n_length); \
            huint##bits##_load_be(&private_key_crt->n,buffer,n_length); \
            huint##wbits##_store_be(e,buffer,sizeof(uint32_t)); \
            huint##bits##_load_be(&private_key_crt->e,buffer,sizeof(uint32_t)); \
            huint##wbits##_store_be(d,buffer,n_length); \
            huint##bits##_load_be(&private_key_crt->d,buffer,n_length); \
            huint##wbits##_store_be(p,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->p,buffer,prime_length); \
            huint##wbits##_store_be(q,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->q,buffer,prime_length); \
            huint##wbits##_store_be(dp,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->dp,buffer,prime_length); \
            huint##wbits##_store_be(dq,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->dq,buffer,prime_length); \
            huint##wbits##_store_be(qinv,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->qinv,buffer,prime_length); \
        } \
        ret = true; \
        break; \
    } \
exit: \
    hsecure_zero(buffer,sizeof(buffer)); \
    hsecure_zero(ctx,sizeof(*ctx)); \
    return ret; \
} \
bool hrsa##bits##_keygen(hrsa##bits##_keygen_context_t *ctx,hrsa##bits##_public_key_t *public_key,hrsa##bits##_private_key_t *private_key,hrsa##bits##_private_key_crt_t *private_key_crt) \
{ \
    return hrsa##bits##_keygen_with_exponent(ctx,public_key,private_key,private_key_crt,65537); \
} \
bool hrsa##bits##_encipher_crt(hrsa_crt_context_t *ctx,hrsa##bits##_cipher_message_t cipher_message,const hrsa##bits##_data_block_t data_block,const hrsa##bits##_private_key_crt_t *key) \
{ \
    if((ctx == NULL) || (cipher_message == NULL) || (data_block == NULL) || (key == NULL)) \
    { \
        return false; \
    } \
    hrsa_crt_key_t *crt=&ctx->key; \
    memset(crt,0,sizeof(*crt)); \
    huint##bits##_store_be((huint##bits##_t *)&key->p,crt->p,sizeof(key->p)); \
    crt->p_length = sizeof(key->p); \
    huint##bits##_store_be((huint##bits##_t *)&key->q,crt->q,sizeof(key->q)); \
    crt->q_length = sizeof(key->q); \
    huint##bits##_store_be((huint##bits##_t *)&key->dp,crt->dp,sizeof(key->dp)); \
    crt->dp_length = sizeof(key->dp); \
    huint##bits##_store_be((huint##bits##_t *)&key->dq,crt->dq,sizeof(key->dq)); \
    crt->dq_length = sizeof(key->dq); \
    huint##bits##_store_be((huint##bits##_t *)&key->qinv,crt->qinv,sizeof(key->qinv)); \
    crt->qinv_length = sizeof(key->qinv); \
    return hrsa_crt_encipher_internal(data_block,sizeof(hrsa##bits##_data_block_t),crt,cipher_message,sizeof(hrsa##bits##_cipher_message_t),ctx->scratch,ctx->state); \
} \
bool hrsa##bits##_encipher_crt_legacy(hrsa##bits##_context_t *ctx,hrsa##bits##_cipher_message_t cipher_message,const hrsa##bits##_data_block_t data_block,const hrsa##bits##_private_key_crt_t *key) \
{ \
    (void)ctx; \
    if((cipher_message == NULL) || (data_block == NULL) || (key == NULL)) \
    { \
        return false; \
    } \
    hrsa_crt_key_t crt; \
    memset(&crt,0,sizeof(crt)); \
    huint##bits##_store_be((huint##bits##_t *)&key->p,crt.p,sizeof(key->p)); \
    crt.p_length = sizeof(key->p); \
    huint##bits##_store_be((huint##bits##_t *)&key->q,crt.q,sizeof(key->q)); \
    crt.q_length = sizeof(key->q); \
    huint##bits##_store_be((huint##bits##_t *)&key->dp,crt.dp,sizeof(key->dp)); \
    crt.dp_length = sizeof(key->dp); \
    huint##bits##_store_be((huint##bits##_t *)&key->dq,crt.dq,sizeof(key->dq)); \
    crt.dq_length = sizeof(key->dq); \
    huint##bits##_store_be((huint##bits##_t *)&key->qinv,crt.qinv,sizeof(key->qinv)); \
    crt.qinv_length = sizeof(key->qinv); \
    huint4128_t scratch[16]; \
    return hrsa_crt_encipher_internal(data_block,sizeof(hrsa##bits##_data_block_t),&crt,cipher_message,sizeof(hrsa##bits##_cipher_message_t),scratch,NULL); \
}

HRSA_KEYGEN_IMPLEMENT(1024,1056)
HRSA_KEYGEN_IMPLEMENT(2048,2080)
HRSA_KEYGEN_IMPLEMENT(3072,3104)
HRSA_KEYGEN_IMPLEMENT(4096,4128)

#undef HRSA_KEYGEN_IMPLEMENT

size_t hrsa_crt_context_size(void)
{
    return sizeof(hrsa_crt_context_t);
}

size_t hrsa_crt_context_alignment(void)
{
    return _Alignof(hrsa_crt_context_t);
}

hrsa_crt_context_t *hrsa_crt_context_init(void *buffer,size_t buffer_size)
{
    if((buffer==NULL) || (buffer_size<sizeof(hrsa_crt_context_t)))
    {
        return NULL;
    }
    if(((uintptr_t)buffer)%_Alignof(hrsa_crt_context_t)!=0)
    {
        return NULL;
    }
    hrsa_crt_context_t *ctx=(hrsa_crt_context_t *)buffer;
    memset(ctx,0,sizeof(*ctx));
    return ctx;
}

void hrsa_crt_context_deinit(hrsa_crt_context_t *ctx)
{
    if(ctx!=NULL)
    {
        memset(ctx,0,sizeof(*ctx));
    }
}

hrsa_crt_context_t *hrsa_crt_context_create(void)
{
    void *buffer=hmalloc(sizeof(hrsa_crt_context_t));
    if(buffer==NULL)
    {
        return NULL;
    }
    hrsa_crt_context_t *ctx=hrsa_crt_context_init(buffer,sizeof(hrsa_crt_context_t));
    if(ctx==NULL)
    {
        hfree(buffer);
    }
    return ctx;
}

void hrsa_crt_context_destroy(hrsa_crt_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hrsa_crt_context_deinit(ctx);
        hfree(ctx);
    }
}
