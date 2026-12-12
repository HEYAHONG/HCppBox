/***************************************************************
 * Name:      hkdf_common.h
 * Purpose:   KDF内部SHA2/HMAC辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHKDF_COMMON_H__
#define __HHKDF_COMMON_H__
#include "hkdf.h"
#include "hsha.h"
#include "hhmac.h"
#include "hsecurezero.h"
#include "string.h"

typedef union
{
    hsha1_context_t sha1;
    hsha2_sha224_context_t sha224;
    hsha2_sha256_context_t sha256;
    hsha2_sha384_context_t sha384;
    hsha2_sha512_context_t sha512;
} hkdf_common_hash_context_t;

typedef union
{
    hhmac_sha1_context_t sha1;
    hhmac_sha2_sha224_context_t sha224;
    hhmac_sha2_sha256_context_t sha256;
    hhmac_sha2_sha384_context_t sha384;
    hhmac_sha2_sha512_context_t sha512;
} hkdf_common_hmac_context_t;

static inline size_t hkdf_common_hash_length(hhkdf_hash_t hash)
{
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
        return 20;
    case HHKDF_HASH_SHA224:
        return 28;
    case HHKDF_HASH_SHA256:
        return 32;
    case HHKDF_HASH_SHA384:
        return 48;
    case HHKDF_HASH_SHA512:
        return 64;
    default:
        return 0;
    }
}

static inline int hkdf_common_hash_starts(hkdf_common_hash_context_t *ctx,hhkdf_hash_t hash)
{
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
        return hsha1_starts(&ctx->sha1);
    case HHKDF_HASH_SHA224:
        return hsha2_sha224_starts(&ctx->sha224);
    case HHKDF_HASH_SHA256:
        return hsha2_sha256_starts(&ctx->sha256);
    case HHKDF_HASH_SHA384:
        return hsha2_sha384_starts(&ctx->sha384);
    case HHKDF_HASH_SHA512:
        return hsha2_sha512_starts(&ctx->sha512);
    default:
        return -1;
    }
}

static inline int hkdf_common_hash_update(hkdf_common_hash_context_t *ctx,hhkdf_hash_t hash,const uint8_t *input,size_t input_length)
{
    if(input_length==0)
    {
        return 0;
    }
    if(input==NULL)
    {
        return -1;
    }
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
        return hsha1_update(&ctx->sha1,input,input_length);
    case HHKDF_HASH_SHA224:
        return hsha2_sha224_update(&ctx->sha224,input,input_length);
    case HHKDF_HASH_SHA256:
        return hsha2_sha256_update(&ctx->sha256,input,input_length);
    case HHKDF_HASH_SHA384:
        return hsha2_sha384_update(&ctx->sha384,input,input_length);
    case HHKDF_HASH_SHA512:
        return hsha2_sha512_update(&ctx->sha512,input,input_length);
    default:
        return -1;
    }
}

static inline int hkdf_common_hash_finish(hkdf_common_hash_context_t *ctx,hhkdf_hash_t hash,uint8_t *output)
{
    int ret=-1;
    size_t hash_length=hkdf_common_hash_length(hash);
    if((output==NULL)||(hash_length==0))
    {
        return -1;
    }
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
        ret=hsha1_finish(&ctx->sha1,(uint8_t *)output);
        break;
    case HHKDF_HASH_SHA224:
        ret=hsha2_sha224_finish(&ctx->sha224,(uint8_t *)output);
        break;
    case HHKDF_HASH_SHA256:
        ret=hsha2_sha256_finish(&ctx->sha256,(uint8_t *)output);
        break;
    case HHKDF_HASH_SHA384:
        ret=hsha2_sha384_finish(&ctx->sha384,(uint8_t *)output);
        break;
    case HHKDF_HASH_SHA512:
        ret=hsha2_sha512_finish(&ctx->sha512,(uint8_t *)output);
        break;
    default:
        break;
    }
    hsecure_zero(ctx,sizeof(*ctx));
    return ret;
}

static inline int hkdf_common_hmac_starts(hkdf_common_hmac_context_t *ctx,hhkdf_hash_t hash,const uint8_t *key,size_t key_length)
{
    memset(ctx,0,sizeof(*ctx));
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
        return hhmac_sha1_starts(&ctx->sha1,key,key_length);
    case HHKDF_HASH_SHA224:
        return hhmac_sha2_sha224_starts(&ctx->sha224,key,key_length);
    case HHKDF_HASH_SHA256:
        return hhmac_sha2_sha256_starts(&ctx->sha256,key,key_length);
    case HHKDF_HASH_SHA384:
        return hhmac_sha2_sha384_starts(&ctx->sha384,key,key_length);
    case HHKDF_HASH_SHA512:
        return hhmac_sha2_sha512_starts(&ctx->sha512,key,key_length);
    default:
        return -1;
    }
}

static inline int hkdf_common_hmac_update(hkdf_common_hmac_context_t *ctx,hhkdf_hash_t hash,const uint8_t *input,size_t input_length)
{
    if(input_length==0)
    {
        return 0;
    }
    if(input==NULL)
    {
        return -1;
    }
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
        return hhmac_sha1_update(&ctx->sha1,input,input_length);
    case HHKDF_HASH_SHA224:
        return hhmac_sha2_sha224_update(&ctx->sha224,input,input_length);
    case HHKDF_HASH_SHA256:
        return hhmac_sha2_sha256_update(&ctx->sha256,input,input_length);
    case HHKDF_HASH_SHA384:
        return hhmac_sha2_sha384_update(&ctx->sha384,input,input_length);
    case HHKDF_HASH_SHA512:
        return hhmac_sha2_sha512_update(&ctx->sha512,input,input_length);
    default:
        return -1;
    }
}

static inline int hkdf_common_hmac_finish(hkdf_common_hmac_context_t *ctx,hhkdf_hash_t hash,uint8_t *output)
{
    int ret=-1;
    size_t hash_length=hkdf_common_hash_length(hash);
    if((output==NULL)||(hash_length==0))
    {
        return -1;
    }
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
        ret=hhmac_sha1_finish(&ctx->sha1);
        if(ret==0)
        {
            memcpy(output,ctx->sha1.hash_result,hash_length);
        }
        break;
    case HHKDF_HASH_SHA224:
        ret=hhmac_sha2_sha224_finish(&ctx->sha224);
        if(ret==0)
        {
            memcpy(output,ctx->sha224.hash_result,hash_length);
        }
        break;
    case HHKDF_HASH_SHA256:
        ret=hhmac_sha2_sha256_finish(&ctx->sha256);
        if(ret==0)
        {
            memcpy(output,ctx->sha256.hash_result,hash_length);
        }
        break;
    case HHKDF_HASH_SHA384:
        ret=hhmac_sha2_sha384_finish(&ctx->sha384);
        if(ret==0)
        {
            memcpy(output,ctx->sha384.hash_result,hash_length);
        }
        break;
    case HHKDF_HASH_SHA512:
        ret=hhmac_sha2_sha512_finish(&ctx->sha512);
        if(ret==0)
        {
            memcpy(output,ctx->sha512.hash_result,hash_length);
        }
        break;
    default:
        break;
    }
    hsecure_zero(ctx,sizeof(*ctx));
    return ret;
}

static inline void hkdf_common_store32(uint8_t output[4],uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

#endif // __HHKDF_COMMON_H__
