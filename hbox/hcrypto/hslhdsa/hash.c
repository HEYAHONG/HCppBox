/*
 * FIPS 205 Section 11.1/11.2 哈希函数。
 *
 * SHAKE参数集全部使用SHAKE256;SHA2参数集在安全类别1使用SHA-256,
 * 在安全类别3/5使用SHA-512(PRF仍使用SHA-256)。
 */
#ifndef HSLHDSA_HASH_C
#define HSLHDSA_HASH_C
#include "../hhmac.h"
#include "../hsecurezero.h"
#include "internal.h"

static const uint8_t hslhdsa_hash_zeros[128]= {0};

static void hslhdsa_hash_init(hslhdsa_hash_ctx_t *hash,const hslhdsa_params_t *params,const uint8_t *pk_seed)
{
    memset(hash,0,sizeof(*hash));
    hash->params=params;
    if(params->is_shake)
    {
        hsha3_shake256_starts(&hash->shake);
        hsha3_shake256_update(&hash->shake,pk_seed,params->n);
    }
    else
    {
        hsha2_sha256_starts(&hash->sha256);
        hsha2_sha256_update(&hash->sha256,pk_seed,params->n);
        hsha2_sha256_update(&hash->sha256,hslhdsa_hash_zeros,64-params->n);
        if(params->n>16)
        {
            hsha2_sha512_starts(&hash->sha512);
            hsha2_sha512_update(&hash->sha512,pk_seed,params->n);
            hsha2_sha512_update(&hash->sha512,hslhdsa_hash_zeros,128-params->n);
        }
    }
}

static void hslhdsa_hash_clear(hslhdsa_hash_ctx_t *hash)
{
    hsecure_zero(hash,sizeof(*hash));
}

/*
 * F(PK.seed,ADRS,M)与T(PK.seed,ADRS,M)使用同一形式,仅输入长度不同。
 */
static void hslhdsa_hash_f(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *message,size_t message_length,uint8_t *output)
{
    const hslhdsa_params_t *params=hash->params;
    size_t adrs_length=hslhdsa_adrs_length(adrs);
    if(params->is_shake)
    {
        hsha3_context_t *ctx=&hash->scratch_shake;
        *ctx=hash->shake;
        hsha3_shake256_update(ctx,adrs->bytes,adrs_length);
        hsha3_shake256_update(ctx,message,message_length);
        hsha3_shake256_finish(ctx,output,params->n);
    }
    else
    {
        /*
         * 所有SHA2参数集的F均使用SHA-256(安全类别3/5亦如此)。
         */
        hsha2_sha256_t digest;
        hsha2_sha256_context_t *ctx=&hash->scratch_sha256;
        *ctx=hash->sha256;
        hsha2_sha256_update(ctx,adrs->bytes,adrs_length);
        hsha2_sha256_update(ctx,message,message_length);
        hsha2_sha256_finish(ctx,digest);
        memcpy(output,digest,params->n);
        hsecure_zero(digest,sizeof(digest));
    }
}

/*
 * T在SHA2安全类别3/5使用SHA-512,其余参数集与F相同。
 */
static void hslhdsa_hash_t(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *message,size_t message_length,uint8_t *output)
{
    const hslhdsa_params_t *params=hash->params;
    size_t adrs_length=hslhdsa_adrs_length(adrs);
    if(params->is_shake || params->n<=16)
    {
        hslhdsa_hash_f(hash,adrs,message,message_length,output);
    }
    else
    {
        hsha2_sha512_t digest;
        hsha2_sha512_context_t *ctx=&hash->scratch_sha512;
        *ctx=hash->sha512;
        hsha2_sha512_update(ctx,adrs->bytes,adrs_length);
        hsha2_sha512_update(ctx,message,message_length);
        hsha2_sha512_finish(ctx,digest);
        memcpy(output,digest,params->n);
        hsecure_zero(digest,sizeof(digest));
    }
}

static void hslhdsa_hash_h(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *left,const uint8_t *right,uint8_t *output)
{
    const hslhdsa_params_t *params=hash->params;
    size_t adrs_length=hslhdsa_adrs_length(adrs);
    if(params->is_shake)
    {
        hsha3_context_t *ctx=&hash->scratch_shake;
        *ctx=hash->shake;
        hsha3_shake256_update(ctx,adrs->bytes,adrs_length);
        hsha3_shake256_update(ctx,left,params->n);
        hsha3_shake256_update(ctx,right,params->n);
        hsha3_shake256_finish(ctx,output,params->n);
    }
    else if(params->n<=16)
    {
        hsha2_sha256_t digest;
        hsha2_sha256_context_t *ctx=&hash->scratch_sha256;
        *ctx=hash->sha256;
        hsha2_sha256_update(ctx,adrs->bytes,adrs_length);
        hsha2_sha256_update(ctx,left,params->n);
        hsha2_sha256_update(ctx,right,params->n);
        hsha2_sha256_finish(ctx,digest);
        memcpy(output,digest,params->n);
        hsecure_zero(digest,sizeof(digest));
    }
    else
    {
        hsha2_sha512_t digest;
        hsha2_sha512_context_t *ctx=&hash->scratch_sha512;
        *ctx=hash->sha512;
        hsha2_sha512_update(ctx,adrs->bytes,adrs_length);
        hsha2_sha512_update(ctx,left,params->n);
        hsha2_sha512_update(ctx,right,params->n);
        hsha2_sha512_finish(ctx,digest);
        memcpy(output,digest,params->n);
        hsecure_zero(digest,sizeof(digest));
    }
}

static void hslhdsa_hash_prf(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint8_t *output)
{
    const hslhdsa_params_t *params=hash->params;
    size_t adrs_length=hslhdsa_adrs_length(adrs);
    hsha2_sha256_t digest;
    if(params->is_shake)
    {
        hsha3_context_t *ctx=&hash->scratch_shake;
        *ctx=hash->shake;
        hsha3_shake256_update(ctx,adrs->bytes,adrs_length);
        hsha3_shake256_update(ctx,sk_seed,params->n);
        hsha3_shake256_finish(ctx,output,params->n);
    }
    else
    {
        /*
         * PRF在所有SHA2参数集均使用SHA-256(含安全类别3/5)。
         */
        hsha2_sha256_context_t *ctx=&hash->scratch_sha256;
        *ctx=hash->sha256;
        hsha2_sha256_update(ctx,adrs->bytes,adrs_length);
        hsha2_sha256_update(ctx,sk_seed,params->n);
        hsha2_sha256_finish(ctx,digest);
        memcpy(output,digest,params->n);
        hsecure_zero(digest,sizeof(digest));
    }
}

static void hslhdsa_hash_mgf1(hslhdsa_hash_ctx_t *hash,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length)
{
    const hslhdsa_params_t *params=hash->params;
    uint8_t counter[4];
    size_t offset=0;
    uint32_t value=0;
    while(offset<output_length)
    {
        size_t block_length=params->n<=16?32:64;
        counter[0]=(uint8_t)(value >> 24);
        counter[1]=(uint8_t)(value >> 16);
        counter[2]=(uint8_t)(value >> 8);
        counter[3]=(uint8_t)value;
        if(params->n<=16)
        {
            hsha2_sha256_t digest;
            hsha2_sha256_context_t *ctx=&hash->scratch_sha256;
            hsha2_sha256_starts(ctx);
            hsha2_sha256_update(ctx,seed,seed_length);
            hsha2_sha256_update(ctx,counter,sizeof(counter));
            hsha2_sha256_finish(ctx,digest);
            if(block_length>output_length-offset)
            {
                block_length=output_length-offset;
            }
            memcpy(output+offset,digest,block_length);
            hsecure_zero(digest,sizeof(digest));
        }
        else
        {
            hsha2_sha512_t digest;
            hsha2_sha512_context_t *ctx=&hash->scratch_sha512;
            hsha2_sha512_starts(ctx);
            hsha2_sha512_update(ctx,seed,seed_length);
            hsha2_sha512_update(ctx,counter,sizeof(counter));
            hsha2_sha512_finish(ctx,digest);
            if(block_length>output_length-offset)
            {
                block_length=output_length-offset;
            }
            memcpy(output+offset,digest,block_length);
            hsecure_zero(digest,sizeof(digest));
        }
        offset+=block_length;
        value++;
    }
}

static void hslhdsa_hash_prf_msg(hslhdsa_hash_ctx_t *hash,const uint8_t *sk_prf,const uint8_t *opt_rand,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,uint8_t *output)
{
    const hslhdsa_params_t *params=hash->params;
    uint8_t domain[2]= {0,(uint8_t)context_length};
    if(params->is_shake)
    {
        hsha3_context_t *ctx=&hash->scratch_shake;
        hsha3_shake256_starts(ctx);
        hsha3_shake256_update(ctx,sk_prf,params->n);
        hsha3_shake256_update(ctx,opt_rand,params->n);
        hsha3_shake256_update(ctx,domain,sizeof(domain));
        hsha3_shake256_update(ctx,context,context_length);
        hsha3_shake256_update(ctx,message,message_length);
        hsha3_shake256_finish(ctx,output,params->n);
    }
    else if(params->n<=16)
    {
        hhmac_sha2_sha256_context_t hmac;
        hhmac_sha2_sha256_starts(&hmac,sk_prf,params->n);
        hhmac_sha2_sha256_update(&hmac,opt_rand,params->n);
        hhmac_sha2_sha256_update(&hmac,domain,sizeof(domain));
        hhmac_sha2_sha256_update(&hmac,context,context_length);
        hhmac_sha2_sha256_update(&hmac,message,message_length);
        hhmac_sha2_sha256_finish(&hmac);
        memcpy(output,hmac.hash_result,params->n);
        hsecure_zero(&hmac,sizeof(hmac));
    }
    else
    {
        hhmac_sha2_sha512_context_t hmac;
        hhmac_sha2_sha512_starts(&hmac,sk_prf,params->n);
        hhmac_sha2_sha512_update(&hmac,opt_rand,params->n);
        hhmac_sha2_sha512_update(&hmac,domain,sizeof(domain));
        hhmac_sha2_sha512_update(&hmac,context,context_length);
        hhmac_sha2_sha512_update(&hmac,message,message_length);
        hhmac_sha2_sha512_finish(&hmac);
        memcpy(output,hmac.hash_result,params->n);
        hsecure_zero(&hmac,sizeof(hmac));
    }
}

static void hslhdsa_hash_h_msg(hslhdsa_hash_ctx_t *hash,const uint8_t *r,const uint8_t *pk_seed,const uint8_t *pk_root,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,uint8_t *output)
{
    const hslhdsa_params_t *params=hash->params;
    uint8_t domain[2]= {0,(uint8_t)context_length};
    uint8_t inner[64];
    uint8_t seed[2*HSLHDSA_MAX_N+sizeof(inner)];
    size_t inner_length=0;
    if(params->is_shake)
    {
        hsha3_context_t *ctx=&hash->scratch_shake;
        hsha3_shake256_starts(ctx);
        hsha3_shake256_update(ctx,r,params->n);
        hsha3_shake256_update(ctx,pk_seed,params->n);
        hsha3_shake256_update(ctx,pk_root,params->n);
        hsha3_shake256_update(ctx,domain,sizeof(domain));
        hsha3_shake256_update(ctx,context,context_length);
        hsha3_shake256_update(ctx,message,message_length);
        hsha3_shake256_finish(ctx,output,params->m);
        return;
    }
    if(params->n<=16)
    {
        hsha2_sha256_context_t *ctx=&hash->scratch_sha256;
        hsha2_sha256_starts(ctx);
        hsha2_sha256_update(ctx,r,params->n);
        hsha2_sha256_update(ctx,pk_seed,params->n);
        hsha2_sha256_update(ctx,pk_root,params->n);
        hsha2_sha256_update(ctx,domain,sizeof(domain));
        hsha2_sha256_update(ctx,context,context_length);
        hsha2_sha256_update(ctx,message,message_length);
        hsha2_sha256_finish(ctx,(uint8_t *)inner);
        inner_length=32;
    }
    else
    {
        hsha2_sha512_context_t *ctx=&hash->scratch_sha512;
        hsha2_sha512_starts(ctx);
        hsha2_sha512_update(ctx,r,params->n);
        hsha2_sha512_update(ctx,pk_seed,params->n);
        hsha2_sha512_update(ctx,pk_root,params->n);
        hsha2_sha512_update(ctx,domain,sizeof(domain));
        hsha2_sha512_update(ctx,context,context_length);
        hsha2_sha512_update(ctx,message,message_length);
        hsha2_sha512_finish(ctx,(uint8_t *)inner);
        inner_length=64;
    }
    memcpy(seed,r,params->n);
    memcpy(seed+params->n,pk_seed,params->n);
    memcpy(seed+2*params->n,inner,inner_length);
    hslhdsa_hash_mgf1(hash,seed,2*params->n+inner_length,output,params->m);
    hsecure_zero(inner,sizeof(inner));
    hsecure_zero(seed,sizeof(seed));
}

#endif /* HSLHDSA_HASH_C */
