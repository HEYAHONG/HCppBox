/***************************************************************
 * Name:      hkbkdf.c
 * Purpose:   实现KBKDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hkbkdf.h"
#include "hkdf_common.h"

static int hkbkdf_update_fixed(hkdf_common_hmac_context_t *ctx,hhkdf_hash_t hash,const uint8_t *label,size_t label_length,const uint8_t *context,size_t context_length,const uint8_t l[4],bool include_l,bool include_separator)
{
    int ret=hkdf_common_hmac_update(ctx,hash,label,label_length);
    if((ret==0)&&include_separator)
    {
        static const uint8_t separator=0;
        ret=hkdf_common_hmac_update(ctx,hash,&separator,1);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(ctx,hash,context,context_length);
    }
    if((ret==0)&&include_l)
    {
        ret=hkdf_common_hmac_update(ctx,hash,l,4);
    }
    return ret;
}

int hkbkdf(hhkdf_hash_t hash,hkbkdf_mode_t mode,const uint8_t *key,size_t key_length,const uint8_t *label,size_t label_length,const uint8_t *context,size_t context_length,const uint8_t *iv,size_t iv_length,uint32_t r_bits,bool include_l,bool include_separator,uint8_t *output,size_t output_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if((hash_length==0)||(key==NULL)||(key_length==0))
    {
        return -1;
    }
    if((label==NULL)&&(label_length!=0))
    {
        return -1;
    }
    if((context==NULL)&&(context_length!=0))
    {
        return -1;
    }
    if((mode!=HKBKDF_MODE_COUNTER)&&(mode!=HKBKDF_MODE_FEEDBACK)&&(mode!=HKBKDF_MODE_DOUBLE_PIPELINE))
    {
        return -1;
    }
    if((r_bits!=8)&&(r_bits!=16)&&(r_bits!=24)&&(r_bits!=32))
    {
        return -1;
    }
    if((mode!=HKBKDF_MODE_FEEDBACK)&&(iv_length!=0))
    {
        return -1;
    }
    if((iv==NULL)&&(iv_length!=0))
    {
        return -1;
    }
    if((mode==HKBKDF_MODE_FEEDBACK)&&(iv_length!=0)&&(iv_length!=hash_length))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>HKBKDF_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }
    if(include_l&&(output_length>(UINT32_MAX/8u)))
    {
        return -1;
    }

    uint64_t blocks=((uint64_t)output_length+(uint64_t)hash_length-1)/(uint64_t)hash_length;
    uint64_t counter_limit=(uint64_t)1<<r_bits;
    if(blocks>=counter_limit)
    {
        return -1;
    }

    uint8_t l[4];
    hkdf_common_store32(l,(uint32_t)(output_length*8u));

    uint8_t feedback[HHKDF_MAX_HASH_LENGTH];
    uint8_t pipeline[HHKDF_MAX_HASH_LENGTH];
    size_t feedback_length=0;
    size_t pipeline_length=0;
    int result=-1;

    if((mode==HKBKDF_MODE_FEEDBACK)&&(iv_length!=0))
    {
        memcpy(feedback,iv,iv_length);
        feedback_length=iv_length;
    }
    if(mode==HKBKDF_MODE_DOUBLE_PIPELINE)
    {
        /*
         * A(0)为Fixed Input Data。
         */
        hkdf_common_hmac_context_t ctx;
        int ret=hkdf_common_hmac_starts(&ctx,hash,key,key_length);
        if(ret==0)
        {
            ret=hkbkdf_update_fixed(&ctx,hash,label,label_length,context,context_length,l,include_l,include_separator);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_finish(&ctx,hash,pipeline);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
        if(ret!=0)
        {
            goto cleanup;
        }
        pipeline_length=hash_length;
    }

    size_t done=0;
    uint32_t counter=1;
    uint8_t counter_bytes[4];
    while(done<output_length)
    {
        hkdf_common_store32(counter_bytes,counter);
        const uint8_t *counter_start=counter_bytes+(4-r_bits/8);
        size_t counter_length=r_bits/8;

        hkdf_common_hmac_context_t ctx;
        int ret=hkdf_common_hmac_starts(&ctx,hash,key,key_length);
        if((ret==0)&&(mode==HKBKDF_MODE_FEEDBACK))
        {
            ret=hkdf_common_hmac_update(&ctx,hash,feedback,feedback_length);
        }
        if((ret==0)&&(mode==HKBKDF_MODE_DOUBLE_PIPELINE))
        {
            /*
             * K(i)使用当前的A(i)。
             */
            ret=hkdf_common_hmac_update(&ctx,hash,pipeline,pipeline_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,counter_start,counter_length);
        }
        if(ret==0)
        {
            ret=hkbkdf_update_fixed(&ctx,hash,label,label_length,context,context_length,l,include_l,include_separator);
        }
        if(ret==0)
        {
            uint8_t block[HHKDF_MAX_HASH_LENGTH];
            ret=hkdf_common_hmac_finish(&ctx,hash,block);
            if(ret==0)
            {
                size_t copy_length=(output_length-done<hash_length)?(output_length-done):hash_length;
                memcpy(output+done,block,copy_length);
                done+=copy_length;
                if(mode==HKBKDF_MODE_FEEDBACK)
                {
                    memcpy(feedback,block,hash_length);
                    feedback_length=hash_length;
                }
                if((mode==HKBKDF_MODE_DOUBLE_PIPELINE)&&(done<output_length))
                {
                    /*
                     * K(i)生成后再推进A(i+1)=PRF(KI,A(i))。
                     */
                    ret=hkdf_common_hmac_starts(&ctx,hash,key,key_length);
                    if(ret==0)
                    {
                        ret=hkdf_common_hmac_update(&ctx,hash,pipeline,pipeline_length);
                    }
                    if(ret==0)
                    {
                        ret=hkdf_common_hmac_finish(&ctx,hash,pipeline);
                    }
                    if(ret==0)
                    {
                        pipeline_length=hash_length;
                    }
                }
            }
            hsecure_zero(block,sizeof(block));
        }
        hsecure_zero(&ctx,sizeof(ctx));
        if(ret!=0)
        {
            goto cleanup;
        }
        counter++;
    }
    result=0;

cleanup:
    hsecure_zero(l,sizeof(l));
    hsecure_zero(feedback,sizeof(feedback));
    hsecure_zero(pipeline,sizeof(pipeline));
    hsecure_zero(counter_bytes,sizeof(counter_bytes));
    if(result!=0)
    {
        hsecure_zero(output,output_length);
    }
    return result;
}
