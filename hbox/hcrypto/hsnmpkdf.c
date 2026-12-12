/***************************************************************
 * Name:      hsnmpkdf.c
 * Purpose:   实现SNMP KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsnmpkdf.h"
#include "hkdf_common.h"

#define HSNMPKDF_PASSWORD_HASH_AMOUNT (1024u*1024u)

int hsnmpkdf(hhkdf_hash_t hash,const uint8_t *engine_id,size_t engine_id_length,const uint8_t *password,size_t password_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if(hash_length==0)
    {
        return -1;
    }
    if((engine_id==NULL)||(engine_id_length==0))
    {
        return -1;
    }
    if((password==NULL)||(password_length<HSNMPKDF_MIN_PASSWORD_LENGTH)||(password_length>HSNMPKDF_MAX_PASSWORD_LENGTH))
    {
        return -1;
    }
    if((output==NULL)||(output_length!=hash_length))
    {
        return -1;
    }

    uint8_t digest[HHKDF_MAX_HASH_LENGTH];
    int ret=-1;

    hkdf_common_hash_context_t ctx;
    ret=hkdf_common_hash_starts(&ctx,hash);
    if(ret==0)
    {
        size_t remaining=HSNMPKDF_PASSWORD_HASH_AMOUNT;
        while((ret==0)&&(remaining>password_length))
        {
            ret=hkdf_common_hash_update(&ctx,hash,password,password_length);
            remaining-=password_length;
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,password,remaining);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_finish(&ctx,hash,digest);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
    }

    if(ret==0)
    {
        ret=hkdf_common_hash_starts(&ctx,hash);
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,digest,hash_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,engine_id,engine_id_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,digest,hash_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_finish(&ctx,hash,output);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
    }

    hsecure_zero(digest,sizeof(digest));
    if(ret!=0)
    {
        hsecure_zero(output,hash_length);
        return -1;
    }
    return 0;
}
