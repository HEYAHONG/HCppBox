/***************************************************************
 * Name:      hsshkdf.c
 * Purpose:   实现SSH KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsshkdf.h"
#include "hkdf_common.h"

int hsshkdf(hhkdf_hash_t hash,hsshkdf_type_t type,const uint8_t *key,size_t key_length,const uint8_t *xcghash,size_t xcghash_length,const uint8_t *session_id,size_t session_id_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if(hash_length==0)
    {
        return -1;
    }
    if((type!=HSSHKDF_TYPE_A)&&(type!=HSSHKDF_TYPE_B)&&(type!=HSSHKDF_TYPE_C)&&(type!=HSSHKDF_TYPE_D)&&(type!=HSSHKDF_TYPE_E)&&(type!=HSSHKDF_TYPE_F))
    {
        return -1;
    }
    if((key==NULL)||(key_length==0))
    {
        return -1;
    }
    if((xcghash==NULL)||(xcghash_length==0))
    {
        return -1;
    }
    if((session_id==NULL)||(session_id_length==0))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>HSSHKDF_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }

    uint8_t block[HHKDF_MAX_HASH_LENGTH];
    size_t done=0;
    int ret=0;
    while(done<output_length)
    {
        hkdf_common_hash_context_t ctx;
        ret=hkdf_common_hash_starts(&ctx,hash);
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,key,key_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,xcghash,xcghash_length);
        }
        if(ret==0)
        {
            if(done==0)
            {
                uint8_t type_byte=(uint8_t)type;
                ret=hkdf_common_hash_update(&ctx,hash,&type_byte,1);
                if(ret==0)
                {
                    ret=hkdf_common_hash_update(&ctx,hash,session_id,session_id_length);
                }
            }
            else
            {
                ret=hkdf_common_hash_update(&ctx,hash,output,done);
            }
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
            hsecure_zero(output,output_length);
            return -1;
        }
        size_t copy_length=(output_length-done<hash_length)?(output_length-done):hash_length;
        memcpy(output+done,block,copy_length);
        done+=copy_length;
    }
    hsecure_zero(block,sizeof(block));
    return 0;
}
