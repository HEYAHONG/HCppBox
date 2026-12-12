/***************************************************************
 * Name:      hsskdf.c
 * Purpose:   实现SSKDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsskdf.h"
#include "hkdf_common.h"

int hsskdf(hhkdf_hash_t hash,hsskdf_mode_t mode,const uint8_t *salt,size_t salt_length,const uint8_t *secret,size_t secret_length,const uint8_t *info,size_t info_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if((hash_length==0)||(secret==NULL)||(secret_length==0))
    {
        return -1;
    }
    if((info==NULL)&&(info_length!=0))
    {
        return -1;
    }
    if((salt==NULL)&&(salt_length!=0))
    {
        return -1;
    }
    if((mode!=HSSKDF_MODE_HASH)&&(mode!=HSSKDF_MODE_HMAC))
    {
        return -1;
    }
    if((mode==HSSKDF_MODE_HASH)&&(salt_length!=0))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>HSSKDF_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }

    uint8_t block[HHKDF_MAX_HASH_LENGTH];
    uint8_t counter_bytes[4];
    size_t done=0;
    uint32_t counter=1;
    while(done<output_length)
    {
        hkdf_common_store32(counter_bytes,counter);
        int ret=-1;
        if(mode==HSSKDF_MODE_HASH)
        {
            hkdf_common_hash_context_t ctx;
            ret=hkdf_common_hash_starts(&ctx,hash);
            if(ret==0)
            {
                ret=hkdf_common_hash_update(&ctx,hash,counter_bytes,sizeof(counter_bytes));
            }
            if(ret==0)
            {
                ret=hkdf_common_hash_update(&ctx,hash,secret,secret_length);
            }
            if(ret==0)
            {
                ret=hkdf_common_hash_update(&ctx,hash,info,info_length);
            }
            if(ret==0)
            {
                ret=hkdf_common_hash_finish(&ctx,hash,block);
            }
            else
            {
                hsecure_zero(&ctx,sizeof(ctx));
            }
        }
        else
        {
            hkdf_common_hmac_context_t ctx;
            ret=hkdf_common_hmac_starts(&ctx,hash,salt,salt_length);
            if(ret==0)
            {
                ret=hkdf_common_hmac_update(&ctx,hash,counter_bytes,sizeof(counter_bytes));
            }
            if(ret==0)
            {
                ret=hkdf_common_hmac_update(&ctx,hash,secret,secret_length);
            }
            if(ret==0)
            {
                ret=hkdf_common_hmac_update(&ctx,hash,info,info_length);
            }
            if(ret==0)
            {
                ret=hkdf_common_hmac_finish(&ctx,hash,block);
            }
            else
            {
                hsecure_zero(&ctx,sizeof(ctx));
            }
        }
        if(ret!=0)
        {
            hsecure_zero(block,sizeof(block));
            hsecure_zero(counter_bytes,sizeof(counter_bytes));
            hsecure_zero(output,output_length);
            return -1;
        }
        size_t copy_length=(output_length-done<hash_length)?(output_length-done):hash_length;
        memcpy(output+done,block,copy_length);
        done+=copy_length;
        counter++;
    }
    hsecure_zero(block,sizeof(block));
    hsecure_zero(counter_bytes,sizeof(counter_bytes));
    return 0;
}
