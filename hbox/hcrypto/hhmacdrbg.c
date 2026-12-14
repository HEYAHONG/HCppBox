/***************************************************************
 * Name:      hhmacdrbg.c
 * Purpose:   实现HMAC-DRBG接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhmacdrbg.h"
#include "hkdf_common.h"
#include "hsecurezero.h"
#include "string.h"

static int hhmac_drbg_hmac(const hhmac_drbg_context_t *ctx,const uint8_t *key,const uint8_t *inbyte,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length,uint8_t *output)
{
    hkdf_common_hmac_context_t hmac_context;
    int ret=hkdf_common_hmac_starts(&hmac_context,ctx->hash,key,ctx->hash_length);
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&hmac_context,ctx->hash,ctx->v,ctx->hash_length);
    }
    if(ret==0 && inbyte!=NULL)
    {
        ret=hkdf_common_hmac_update(&hmac_context,ctx->hash,inbyte,1);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&hmac_context,ctx->hash,in1,in1_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&hmac_context,ctx->hash,in2,in2_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&hmac_context,ctx->hash,in3,in3_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_finish(&hmac_context,ctx->hash,output);
    }
    else
    {
        hsecure_zero(&hmac_context,sizeof(hmac_context));
    }
    return ret;
}

static int hhmac_drbg_update_step(hhmac_drbg_context_t *ctx,const uint8_t *inbyte,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length)
{
    uint8_t new_k[HHKDF_MAX_HASH_LENGTH];
    uint8_t new_v[HHKDF_MAX_HASH_LENGTH];
    int ret=hhmac_drbg_hmac(ctx,ctx->k,inbyte,in1,in1_length,in2,in2_length,in3,in3_length,new_k);
    if(ret==0)
    {
        memcpy(ctx->k,new_k,ctx->hash_length);
        ret=hhmac_drbg_hmac(ctx,ctx->k,NULL,NULL,0,NULL,0,NULL,0,new_v);
    }
    if(ret==0)
    {
        memcpy(ctx->v,new_v,ctx->hash_length);
    }
    hsecure_zero(new_k,sizeof(new_k));
    hsecure_zero(new_v,sizeof(new_v));
    return ret;
}

static int hhmac_drbg_update(hhmac_drbg_context_t *ctx,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length)
{
    const uint8_t inbyte_zero=0x00;
    const uint8_t inbyte_one=0x01;
    int ret=hhmac_drbg_update_step(ctx,&inbyte_zero,in1,in1_length,in2,in2_length,in3,in3_length);
    if(ret==0 && (in1_length!=0 || in2_length!=0 || in3_length!=0))
    {
        ret=hhmac_drbg_update_step(ctx,&inbyte_one,in1,in1_length,in2,in2_length,in3,in3_length);
    }
    return ret;
}

static int hhmac_drbg_check_input(const uint8_t *input,size_t input_length)
{
    return (input==NULL && input_length!=0) ? -1 : 0;
}

int hhmac_drbg_instantiate(hhmac_drbg_context_t *ctx,hhkdf_hash_t hash,const uint8_t *entropy,size_t entropy_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *personalization,size_t personalization_length)
{
    size_t hash_length=hhkdf_hash_length(hash);
    if(ctx==NULL || hash_length==0 || entropy==NULL || entropy_length==0)
    {
        return -1;
    }
    if(entropy_length<(hash_length/2))
    {
        //熵输入长度不得低于安全强度(hash_length/2)
        return -1;
    }
    if(hhmac_drbg_check_input(nonce,nonce_length)!=0 || hhmac_drbg_check_input(personalization,personalization_length)!=0)
    {
        return -1;
    }
    hhmac_drbg_cleanup(ctx);
    ctx->hash=hash;
    ctx->hash_length=hash_length;
    ctx->reseed_interval=HHMAC_DRBG_RESEED_INTERVAL;
    memset(ctx->k,0x00,sizeof(ctx->k));
    memset(ctx->v,0x01,sizeof(ctx->v));
    if(hhmac_drbg_update(ctx,entropy,entropy_length,nonce,nonce_length,personalization,personalization_length)!=0)
    {
        hhmac_drbg_cleanup(ctx);
        return -1;
    }
    ctx->reseed_counter=1;
    ctx->initialized=true;
    return 0;
}

int hhmac_drbg_reseed(hhmac_drbg_context_t *ctx,const uint8_t *entropy,size_t entropy_length,const uint8_t *additional,size_t additional_length)
{
    if(ctx==NULL || !ctx->initialized || entropy==NULL || entropy_length==0)
    {
        return -1;
    }
    if(entropy_length<(ctx->hash_length/2))
    {
        //熵输入长度不得低于安全强度(hash_length/2)
        return -1;
    }
    if(hhmac_drbg_check_input(additional,additional_length)!=0)
    {
        return -1;
    }
    if(hhmac_drbg_update(ctx,entropy,entropy_length,additional,additional_length,NULL,0)!=0)
    {
        return -1;
    }
    ctx->reseed_counter=1;
    return 0;
}

int hhmac_drbg_generate(hhmac_drbg_context_t *ctx,uint8_t *output,size_t output_length,const uint8_t *additional,size_t additional_length)
{
    if(ctx==NULL || !ctx->initialized || output==NULL || output_length==0 || output_length>HHMAC_DRBG_MAX_OUTPUT_LENGTH)
    {
        return -1;
    }
    if(hhmac_drbg_check_input(additional,additional_length)!=0)
    {
        return -1;
    }
    if(ctx->reseed_counter>ctx->reseed_interval)
    {
        return -2;
    }
    if(additional_length!=0)
    {
        if(hhmac_drbg_update(ctx,additional,additional_length,NULL,0,NULL,0)!=0)
        {
            return -1;
        }
    }
    size_t offset=0;
    while(offset<output_length)
    {
        uint8_t block[HHKDF_MAX_HASH_LENGTH];
        if(hhmac_drbg_hmac(ctx,ctx->k,NULL,NULL,0,NULL,0,NULL,0,block)!=0)
        {
            hsecure_zero(block,sizeof(block));
            return -1;
        }
        memcpy(ctx->v,block,ctx->hash_length);
        size_t copy_length=output_length-offset;
        if(copy_length>ctx->hash_length)
        {
            copy_length=ctx->hash_length;
        }
        memcpy(output+offset,block,copy_length);
        hsecure_zero(block,sizeof(block));
        offset+=copy_length;
    }
    if(hhmac_drbg_update(ctx,additional,additional_length,NULL,0,NULL,0)!=0)
    {
        return -1;
    }
    ctx->reseed_counter++;
    return 0;
}

int hhmac_drbg_set_reseed_interval(hhmac_drbg_context_t *ctx,uint64_t interval)
{
    if(ctx==NULL || interval==0 || interval>HHMAC_DRBG_RESEED_INTERVAL)
    {
        return -1;
    }
    ctx->reseed_interval=interval;
    return 0;
}

void hhmac_drbg_cleanup(hhmac_drbg_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hsecure_zero(ctx,sizeof(*ctx));
    }
}
