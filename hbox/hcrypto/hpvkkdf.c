/***************************************************************
 * Name:      hpvkkdf.c
 * Purpose:   实现PVK KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpvkkdf.h"
#include "hmd4.h"
#include "hmd5.h"
#include "hsha.h"
#include "hsecurezero.h"

int hpvkkdf(hpvkkdf_hash_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint8_t *output,size_t output_length)
{
    size_t digest_length=0;
    switch(hash)
    {
    case HPVKKDF_HASH_MD4:
    case HPVKKDF_HASH_MD5:
        digest_length=16;
        break;
    case HPVKKDF_HASH_SHA1:
        digest_length=20;
        break;
    default:
        return -1;
    }
    if((password==NULL)||(salt==NULL))
    {
        return -1;
    }
    if((output==NULL)||(output_length!=digest_length))
    {
        return -1;
    }

    int ret=-1;
    switch(hash)
    {
    case HPVKKDF_HASH_MD4:
    {
        hmd4_context_t ctx;
        ret=hmd4_starts(&ctx);
        if(ret==0)
        {
            ret=hmd4_update(&ctx,salt,salt_length);
        }
        if(ret==0)
        {
            ret=hmd4_update(&ctx,password,password_length);
        }
        if(ret==0)
        {
            ret=hmd4_finish(&ctx,(uint8_t *)output);
        }
        hsecure_zero(&ctx,sizeof(ctx));
        break;
    }
    case HPVKKDF_HASH_MD5:
    {
        hmd5_context_t ctx;
        ret=hmd5_starts(&ctx);
        if(ret==0)
        {
            ret=hmd5_update(&ctx,salt,salt_length);
        }
        if(ret==0)
        {
            ret=hmd5_update(&ctx,password,password_length);
        }
        if(ret==0)
        {
            ret=hmd5_finish(&ctx,(uint8_t *)output);
        }
        hsecure_zero(&ctx,sizeof(ctx));
        break;
    }
    case HPVKKDF_HASH_SHA1:
    {
        hsha1_context_t ctx;
        ret=hsha1_starts(&ctx);
        if(ret==0)
        {
            ret=hsha1_update(&ctx,salt,salt_length);
        }
        if(ret==0)
        {
            ret=hsha1_update(&ctx,password,password_length);
        }
        if(ret==0)
        {
            ret=hsha1_finish(&ctx,(uint8_t *)output);
        }
        hsecure_zero(&ctx,sizeof(ctx));
        break;
    }
    default:
        break;
    }
    if(ret!=0)
    {
        hsecure_zero(output,digest_length);
        return -1;
    }
    return 0;
}
