/***************************************************************
 * Name:      hkdf.c
 * Purpose:   实现HKDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hkdf.h"
#include "hkdf_common.h"

size_t hhkdf_hash_length(hhkdf_hash_t hash)
{
    return hkdf_common_hash_length(hash);
}

int hhkdf_extract(hhkdf_hash_t hash,const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,uint8_t *prk,size_t prk_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if((hash_length==0)||(prk==NULL)||(prk_length!=hash_length))
    {
        return -1;
    }
    if((salt==NULL)&&(salt_length!=0))
    {
        return -1;
    }
    if((ikm==NULL)&&(ikm_length!=0))
    {
        return -1;
    }
    hkdf_common_hmac_context_t ctx;
    int ret=hkdf_common_hmac_starts(&ctx,hash,salt,salt_length);
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,hash,ikm,ikm_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_finish(&ctx,hash,prk);
    }
    else
    {
        hsecure_zero(&ctx,sizeof(ctx));
    }
    if(ret!=0)
    {
        hsecure_zero(prk,prk_length);
        return -1;
    }
    return 0;
}

int hhkdf_expand(hhkdf_hash_t hash,const uint8_t *prk,size_t prk_length,const uint8_t *info,size_t info_length,uint8_t *okm,size_t okm_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if((hash_length==0)||(prk==NULL)||(prk_length!=hash_length))
    {
        return -1;
    }
    if((info==NULL)&&(info_length!=0))
    {
        return -1;
    }
    if((okm==NULL)&&(okm_length!=0))
    {
        return -1;
    }
    if(okm_length>HHKDF_MAX_OUTPUT_LENGTH)
    {
        return -1;
    }
    if(okm_length>(255u*hash_length))
    {
        return -1;
    }
    if(okm_length==0)
    {
        return 0;
    }

    uint8_t t[HHKDF_MAX_HASH_LENGTH];
    size_t t_length=0;
    size_t done=0;
    uint8_t counter=1;
    while(done<okm_length)
    {
        hkdf_common_hmac_context_t ctx;
        int ret=hkdf_common_hmac_starts(&ctx,hash,prk,prk_length);
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,t,t_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,info,info_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,&counter,1);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_finish(&ctx,hash,t);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
        if(ret!=0)
        {
            hsecure_zero(t,sizeof(t));
            hsecure_zero(okm,okm_length);
            return -1;
        }
        t_length=hash_length;
        size_t copy_length=(okm_length-done<hash_length)?(okm_length-done):hash_length;
        memcpy(okm+done,t,copy_length);
        done+=copy_length;
        counter++;
    }
    hsecure_zero(t,sizeof(t));
    return 0;
}

int hhkdf(hhkdf_hash_t hash,const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,const uint8_t *info,size_t info_length,uint8_t *okm,size_t okm_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if(hash_length==0)
    {
        return -1;
    }
    uint8_t prk[HHKDF_MAX_HASH_LENGTH];
    int ret=hhkdf_extract(hash,salt,salt_length,ikm,ikm_length,prk,hash_length);
    if(ret==0)
    {
        ret=hhkdf_expand(hash,prk,hash_length,info,info_length,okm,okm_length);
    }
    hsecure_zero(prk,sizeof(prk));
    return ret;
}
