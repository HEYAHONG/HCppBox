/***************************************************************
 * Name:      hx963kdf.c
 * Purpose:   实现X963KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx963kdf.h"
#include "hkdf_common.h"

int hx963kdf(hhkdf_hash_t hash,const uint8_t *secret,size_t secret_length,const uint8_t *info,size_t info_length,uint8_t *output,size_t output_length)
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
    if((output==NULL)||(output_length==0)||(output_length>HX963KDF_MAX_OUTPUT_LENGTH))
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
        hkdf_common_hash_context_t ctx;
        int ret=hkdf_common_hash_starts(&ctx,hash);
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,secret,secret_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,counter_bytes,sizeof(counter_bytes));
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
