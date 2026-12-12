/***************************************************************
 * Name:      hpbkdf1.c
 * Purpose:   实现PBKDF1接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpbkdf1.h"
#include "hmd5.h"
#include "hsha.h"
#include "hsecurezero.h"
#include "string.h"

static int hpbkdf1_digest(hpbkdf1_hash_t hash,const uint8_t *input,size_t input_length,uint8_t *output)
{
    switch(hash)
    {
    case HPBKDF1_HASH_MD5:
        return hmd5_md5(input,input_length,(uint8_t *)output);
    case HPBKDF1_HASH_SHA1:
        return hsha1_sha(input,input_length,(uint8_t *)output);
    default:
        return -1;
    }
}

int hpbkdf1(hpbkdf1_hash_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint8_t *output,size_t output_length)
{
    size_t digest_length=0;
    switch(hash)
    {
    case HPBKDF1_HASH_MD5:
        digest_length=16;
        break;
    case HPBKDF1_HASH_SHA1:
        digest_length=20;
        break;
    default:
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
    if((iterations==0)||(iterations>HPBKDF1_MAX_ITERATIONS))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>digest_length))
    {
        return -1;
    }

    uint8_t digest[20];
    int ret=-1;
    if(hash==HPBKDF1_HASH_MD5)
    {
        hmd5_context_t ctx;
        ret=hmd5_starts(&ctx);
        if(ret==0)
        {
            ret=hmd5_update(&ctx,password,password_length);
        }
        if(ret==0)
        {
            ret=hmd5_update(&ctx,salt,salt_length);
        }
        if(ret==0)
        {
            ret=hmd5_finish(&ctx,(uint8_t *)digest);
        }
        hsecure_zero(&ctx,sizeof(ctx));
    }
    else
    {
        hsha1_context_t ctx;
        ret=hsha1_starts(&ctx);
        if(ret==0)
        {
            ret=hsha1_update(&ctx,password,password_length);
        }
        if(ret==0)
        {
            ret=hsha1_update(&ctx,salt,salt_length);
        }
        if(ret==0)
        {
            ret=hsha1_finish(&ctx,(uint8_t *)digest);
        }
        hsecure_zero(&ctx,sizeof(ctx));
    }

    for(uint32_t i=1; (ret==0)&&(i<iterations); i++)
    {
        uint8_t next[20];
        ret=hpbkdf1_digest(hash,digest,digest_length,next);
        if(ret==0)
        {
            memcpy(digest,next,digest_length);
        }
        hsecure_zero(next,sizeof(next));
    }

    if(ret==0)
    {
        memcpy(output,digest,output_length);
    }
    hsecure_zero(digest,sizeof(digest));
    if(ret!=0)
    {
        hsecure_zero(output,output_length);
        return -1;
    }
    return 0;
}
