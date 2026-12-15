/***************************************************************
 * Name:      hpbkdf2.c
 * Purpose:   实现PBKDF2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpbkdf2.h"
#include "hhmac.h"
#include "hsecurezero.h"
#include "string.h"

typedef union
{
    hhmac_sha1_context_t sha1;
    hhmac_sha2_sha224_context_t sha224;
    hhmac_sha2_sha256_context_t sha256;
    hhmac_sha2_sha384_context_t sha384;
    hhmac_sha2_sha512_context_t sha512;
    hhmac_sha3_224_context_t sha3_224;
    hhmac_sha3_256_context_t sha3_256;
    hhmac_sha3_384_context_t sha3_384;
    hhmac_sha3_512_context_t sha3_512;
} hpbkdf2_hmac_context_t;

size_t hpbkdf2_hash_length(hpbkdf2_hash_t hash)
{
    switch(hash)
    {
    case HPBKDF2_HASH_SHA1:
        return 20;
    case HPBKDF2_HASH_SHA224:
        return 28;
    case HPBKDF2_HASH_SHA256:
        return 32;
    case HPBKDF2_HASH_SHA384:
        return 48;
    case HPBKDF2_HASH_SHA512:
        return 64;
    case HPBKDF2_HASH_SHA3_224:
        return 28;
    case HPBKDF2_HASH_SHA3_256:
        return 32;
    case HPBKDF2_HASH_SHA3_384:
        return 48;
    case HPBKDF2_HASH_SHA3_512:
        return 64;
    default:
        return 0;
    }
}

static int hpbkdf2_hmac_starts(hpbkdf2_hmac_context_t *ctx,hpbkdf2_hash_t hash,const uint8_t *key,size_t key_length)
{
    memset(ctx,0,sizeof(*ctx));
    switch(hash)
    {
    case HPBKDF2_HASH_SHA1:
        return hhmac_sha1_starts(&ctx->sha1,key,key_length);
    case HPBKDF2_HASH_SHA224:
        return hhmac_sha2_sha224_starts(&ctx->sha224,key,key_length);
    case HPBKDF2_HASH_SHA256:
        return hhmac_sha2_sha256_starts(&ctx->sha256,key,key_length);
    case HPBKDF2_HASH_SHA384:
        return hhmac_sha2_sha384_starts(&ctx->sha384,key,key_length);
    case HPBKDF2_HASH_SHA512:
        return hhmac_sha2_sha512_starts(&ctx->sha512,key,key_length);
    case HPBKDF2_HASH_SHA3_224:
        return hhmac_sha3_224_starts(&ctx->sha3_224,key,key_length);
    case HPBKDF2_HASH_SHA3_256:
        return hhmac_sha3_256_starts(&ctx->sha3_256,key,key_length);
    case HPBKDF2_HASH_SHA3_384:
        return hhmac_sha3_384_starts(&ctx->sha3_384,key,key_length);
    case HPBKDF2_HASH_SHA3_512:
        return hhmac_sha3_512_starts(&ctx->sha3_512,key,key_length);
    default:
        return -1;
    }
}

static int hpbkdf2_hmac_update(hpbkdf2_hmac_context_t *ctx,hpbkdf2_hash_t hash,const uint8_t *input,size_t input_length)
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
    case HPBKDF2_HASH_SHA1:
        return hhmac_sha1_update(&ctx->sha1,input,input_length);
    case HPBKDF2_HASH_SHA224:
        return hhmac_sha2_sha224_update(&ctx->sha224,input,input_length);
    case HPBKDF2_HASH_SHA256:
        return hhmac_sha2_sha256_update(&ctx->sha256,input,input_length);
    case HPBKDF2_HASH_SHA384:
        return hhmac_sha2_sha384_update(&ctx->sha384,input,input_length);
    case HPBKDF2_HASH_SHA512:
        return hhmac_sha2_sha512_update(&ctx->sha512,input,input_length);
    case HPBKDF2_HASH_SHA3_224:
        return hhmac_sha3_224_update(&ctx->sha3_224,input,input_length);
    case HPBKDF2_HASH_SHA3_256:
        return hhmac_sha3_256_update(&ctx->sha3_256,input,input_length);
    case HPBKDF2_HASH_SHA3_384:
        return hhmac_sha3_384_update(&ctx->sha3_384,input,input_length);
    case HPBKDF2_HASH_SHA3_512:
        return hhmac_sha3_512_update(&ctx->sha3_512,input,input_length);
    default:
        return -1;
    }
}

static int hpbkdf2_hmac_finish(hpbkdf2_hmac_context_t *ctx,hpbkdf2_hash_t hash,uint8_t *output)
{
    size_t hash_length=hpbkdf2_hash_length(hash);
    int ret=-1;
    if((output==NULL)||(hash_length==0))
    {
        return -1;
    }
    switch(hash)
    {
    case HPBKDF2_HASH_SHA1:
        ret=hhmac_sha1_finish(&ctx->sha1);
        if(ret==0)
        {
            memcpy(output,ctx->sha1.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA224:
        ret=hhmac_sha2_sha224_finish(&ctx->sha224);
        if(ret==0)
        {
            memcpy(output,ctx->sha224.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA256:
        ret=hhmac_sha2_sha256_finish(&ctx->sha256);
        if(ret==0)
        {
            memcpy(output,ctx->sha256.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA384:
        ret=hhmac_sha2_sha384_finish(&ctx->sha384);
        if(ret==0)
        {
            memcpy(output,ctx->sha384.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA512:
        ret=hhmac_sha2_sha512_finish(&ctx->sha512);
        if(ret==0)
        {
            memcpy(output,ctx->sha512.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA3_224:
        ret=hhmac_sha3_224_finish(&ctx->sha3_224);
        if(ret==0)
        {
            memcpy(output,ctx->sha3_224.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA3_256:
        ret=hhmac_sha3_256_finish(&ctx->sha3_256);
        if(ret==0)
        {
            memcpy(output,ctx->sha3_256.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA3_384:
        ret=hhmac_sha3_384_finish(&ctx->sha3_384);
        if(ret==0)
        {
            memcpy(output,ctx->sha3_384.hash_result,hash_length);
        }
        break;
    case HPBKDF2_HASH_SHA3_512:
        ret=hhmac_sha3_512_finish(&ctx->sha3_512);
        if(ret==0)
        {
            memcpy(output,ctx->sha3_512.hash_result,hash_length);
        }
        break;
    default:
        break;
    }
    hsecure_zero(ctx,sizeof(*ctx));
    return ret;
}

int hpbkdf2(hpbkdf2_hash_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint8_t *output,size_t output_length)
{
    size_t hash_length=hpbkdf2_hash_length(hash);
    if(hash_length==0)
    {
        return -1;
    }
    if((password==NULL)&&(password_length!=0))
    {
        return -1;
    }
    if((salt==NULL)&&(salt_length!=0))
    {
        return -1;
    }
    if(salt_length>HPBKDF2_MAX_SALT_LENGTH)
    {
        return -1;
    }
    if((iterations==0)||(iterations>HPBKDF2_MAX_ITERATIONS))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>HPBKDF2_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }

    hpbkdf2_hmac_context_t ctx;
    uint8_t u[64];
    uint8_t t[64];
    size_t offset=0;
    uint32_t block=1;
    int ret=0;
    while(offset<output_length)
    {
        uint8_t counter[4]=
        {
            (uint8_t)(block>>24),
            (uint8_t)(block>>16),
            (uint8_t)(block>>8),
            (uint8_t)block
        };

        ret=hpbkdf2_hmac_starts(&ctx,hash,password,password_length);
        if(ret==0)
        {
            ret=hpbkdf2_hmac_update(&ctx,hash,salt,salt_length);
        }
        if(ret==0)
        {
            ret=hpbkdf2_hmac_update(&ctx,hash,counter,sizeof(counter));
        }
        if(ret==0)
        {
            ret=hpbkdf2_hmac_finish(&ctx,hash,u);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
        if(ret!=0)
        {
            break;
        }
        memcpy(t,u,hash_length);

        for(uint32_t i=1; i<iterations; i++)
        {
            ret=hpbkdf2_hmac_starts(&ctx,hash,password,password_length);
            if(ret==0)
            {
                ret=hpbkdf2_hmac_update(&ctx,hash,u,hash_length);
            }
            if(ret==0)
            {
                ret=hpbkdf2_hmac_finish(&ctx,hash,u);
            }
            else
            {
                hsecure_zero(&ctx,sizeof(ctx));
            }
            if(ret!=0)
            {
                break;
            }
            for(size_t j=0; j<hash_length; j++)
            {
                t[j]^=u[j];
            }
        }
        if(ret!=0)
        {
            break;
        }

        size_t copy_length=output_length-offset;
        if(copy_length>hash_length)
        {
            copy_length=hash_length;
        }
        memcpy(output+offset,t,copy_length);
        offset+=copy_length;
        block++;
    }

    hsecure_zero(u,sizeof(u));
    hsecure_zero(t,sizeof(t));
    if(ret!=0)
    {
        hsecure_zero(output,output_length);
        return -1;
    }
    return 0;
}
