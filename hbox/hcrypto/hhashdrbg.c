/***************************************************************
 * Name:      hhashdrbg.c
 * Purpose:   实现Hash-DRBG接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhashdrbg.h"
#include "hkdf_common.h"
#include "hsecurezero.h"
#include "string.h"

static size_t hhash_drbg_seed_length(hhkdf_hash_t hash)
{
    switch(hash)
    {
    case HHKDF_HASH_SHA1:
    case HHKDF_HASH_SHA224:
    case HHKDF_HASH_SHA256:
        return 440/8;
    case HHKDF_HASH_SHA384:
    case HHKDF_HASH_SHA512:
        return 888/8;
    default:
        return 0;
    }
}

static int hhash_drbg_hash(hhkdf_hash_t hash,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length,uint8_t *output)
{
    hkdf_common_hash_context_t hash_context;
    int ret=hkdf_common_hash_starts(&hash_context,hash);
    if(ret==0)
    {
        ret=hkdf_common_hash_update(&hash_context,hash,in1,in1_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hash_update(&hash_context,hash,in2,in2_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hash_update(&hash_context,hash,in3,in3_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hash_finish(&hash_context,hash,output);
    }
    else
    {
        hsecure_zero(&hash_context,sizeof(hash_context));
    }
    return ret;
}

static int hhash_drbg_hash_df(const hhash_drbg_context_t *ctx,bool has_prefix,uint8_t prefix,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length,uint8_t *output)
{
    uint8_t tmp[6];
    uint8_t block[HHKDF_MAX_HASH_LENGTH];
    size_t tmp_length=0;
    size_t offset=0;
    uint8_t counter=1;
    if(ctx==NULL || ctx->seed_length>HHASH_DRBG_MAX_SEED_LENGTH || ctx->seed_length==0 || ctx->hash_length==0)
    {
        return -1;
    }
    tmp[tmp_length++]=counter;
    hkdf_common_store32(&tmp[tmp_length],(uint32_t)(ctx->seed_length*8));
    tmp_length+=4;
    if(has_prefix)
    {
        tmp[tmp_length++]=prefix;
    }
    while(offset<ctx->seed_length)
    {
        hkdf_common_hash_context_t hash_context;
        int ret=hkdf_common_hash_starts(&hash_context,ctx->hash);
        size_t copy_length=ctx->seed_length-offset;
        if(copy_length>ctx->hash_length)
        {
            copy_length=ctx->hash_length;
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&hash_context,ctx->hash,tmp,tmp_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&hash_context,ctx->hash,in1,in1_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&hash_context,ctx->hash,in2,in2_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&hash_context,ctx->hash,in3,in3_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_finish(&hash_context,ctx->hash,block);
        }
        else
        {
            hsecure_zero(&hash_context,sizeof(hash_context));
        }
        if(ret!=0)
        {
            hsecure_zero(tmp,sizeof(tmp));
            hsecure_zero(block,sizeof(block));
            return -1;
        }
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
        counter++;
        tmp[0]=counter;
        if(counter==0 && offset<ctx->seed_length)
        {
            hsecure_zero(tmp,sizeof(tmp));
            hsecure_zero(block,sizeof(block));
            return -1;
        }
    }
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(block,sizeof(block));
    return 0;
}

static void hhash_drbg_add(uint8_t *dst,size_t dst_length,const uint8_t *src,size_t src_length)
{
    size_t dst_offset=dst_length;
    size_t src_offset=src_length;
    uint16_t carry=0;
    if(dst==NULL || src==NULL || src_length==0 || src_length>dst_length)
    {
        return;
    }
    while(src_offset>0)
    {
        uint16_t value;
        dst_offset--;
        src_offset--;
        value=(uint16_t)dst[dst_offset]+(uint16_t)src[src_offset]+carry;
        dst[dst_offset]=(uint8_t)value;
        carry=(uint16_t)(value>>8);
    }
    while(carry!=0 && dst_offset>0)
    {
        uint16_t value;
        dst_offset--;
        value=(uint16_t)dst[dst_offset]+carry;
        dst[dst_offset]=(uint8_t)value;
        carry=(uint16_t)(value>>8);
    }
}

static int hhash_drbg_check_input(const uint8_t *input,size_t input_length)
{
    return (input==NULL && input_length!=0) ? -1 : 0;
}

int hhash_drbg_instantiate(hhash_drbg_context_t *ctx,hhkdf_hash_t hash,const uint8_t *entropy,size_t entropy_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *personalization,size_t personalization_length)
{
    size_t hash_length=hhkdf_hash_length(hash);
    size_t seed_length=hhash_drbg_seed_length(hash);
    if(ctx==NULL || hash_length==0 || seed_length==0 || entropy==NULL || entropy_length==0)
    {
        return -1;
    }
    if(entropy_length<(hash_length/2))
    {
        //熵输入长度不得低于安全强度(hash_length/2)
        return -1;
    }
    if(hhash_drbg_check_input(nonce,nonce_length)!=0 || hhash_drbg_check_input(personalization,personalization_length)!=0)
    {
        return -1;
    }
    hhash_drbg_cleanup(ctx);
    ctx->hash=hash;
    ctx->hash_length=hash_length;
    ctx->seed_length=seed_length;
    ctx->reseed_interval=HHASH_DRBG_RESEED_INTERVAL;
    if(hhash_drbg_hash_df(ctx,false,0,entropy,entropy_length,nonce,nonce_length,personalization,personalization_length,ctx->v)!=0)
    {
        hhash_drbg_cleanup(ctx);
        return -1;
    }
    if(hhash_drbg_hash_df(ctx,true,0x00,ctx->v,ctx->seed_length,NULL,0,NULL,0,ctx->c)!=0)
    {
        hhash_drbg_cleanup(ctx);
        return -1;
    }
    ctx->reseed_counter=1;
    ctx->initialized=true;
    return 0;
}

int hhash_drbg_reseed(hhash_drbg_context_t *ctx,const uint8_t *entropy,size_t entropy_length,const uint8_t *additional,size_t additional_length)
{
    uint8_t new_v[HHASH_DRBG_MAX_SEED_LENGTH];
    if(ctx==NULL || !ctx->initialized || entropy==NULL || entropy_length==0)
    {
        return -1;
    }
    if(entropy_length<(ctx->hash_length/2))
    {
        //熵输入长度不得低于安全强度(hash_length/2)
        return -1;
    }
    if(hhash_drbg_check_input(additional,additional_length)!=0)
    {
        return -1;
    }
    if(hhash_drbg_hash_df(ctx,true,0x01,ctx->v,ctx->seed_length,entropy,entropy_length,additional,additional_length,new_v)!=0)
    {
        hsecure_zero(new_v,sizeof(new_v));
        return -1;
    }
    memcpy(ctx->v,new_v,ctx->seed_length);
    hsecure_zero(new_v,sizeof(new_v));
    if(hhash_drbg_hash_df(ctx,true,0x00,ctx->v,ctx->seed_length,NULL,0,NULL,0,ctx->c)!=0)
    {
        return -1;
    }
    ctx->reseed_counter=1;
    return 0;
}

int hhash_drbg_generate(hhash_drbg_context_t *ctx,uint8_t *output,size_t output_length,const uint8_t *additional,size_t additional_length)
{
    uint8_t block[HHKDF_MAX_HASH_LENGTH];
    uint8_t data[HHASH_DRBG_MAX_SEED_LENGTH];
    uint8_t counter[4];
    uint8_t inbyte;
    size_t offset=0;
    if(ctx==NULL || !ctx->initialized || output==NULL || output_length==0 || output_length>HHASH_DRBG_MAX_OUTPUT_LENGTH)
    {
        return -1;
    }
    if(hhash_drbg_check_input(additional,additional_length)!=0)
    {
        return -1;
    }
    if(ctx->reseed_counter>ctx->reseed_interval)
    {
        return -2;
    }
    if(additional_length!=0)
    {
        inbyte=0x02;
        if(hhash_drbg_hash(ctx->hash,&inbyte,1,ctx->v,ctx->seed_length,additional,additional_length,block)!=0)
        {
            hsecure_zero(block,sizeof(block));
            return -1;
        }
        hhash_drbg_add(ctx->v,ctx->seed_length,block,ctx->hash_length);
        hsecure_zero(block,sizeof(block));
    }
    memcpy(data,ctx->v,ctx->seed_length);
    while(offset<output_length)
    {
        size_t copy_length=output_length-offset;
        if(hhash_drbg_hash(ctx->hash,data,ctx->seed_length,NULL,0,NULL,0,block)!=0)
        {
            hsecure_zero(block,sizeof(block));
            hsecure_zero(data,sizeof(data));
            return -1;
        }
        if(copy_length>ctx->hash_length)
        {
            copy_length=ctx->hash_length;
        }
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
        inbyte=0x01;
        hhash_drbg_add(data,ctx->seed_length,&inbyte,1);
    }
    hsecure_zero(block,sizeof(block));
    hsecure_zero(data,sizeof(data));
    inbyte=0x03;
    if(hhash_drbg_hash(ctx->hash,&inbyte,1,ctx->v,ctx->seed_length,NULL,0,block)!=0)
    {
        hsecure_zero(block,sizeof(block));
        return -1;
    }
    hhash_drbg_add(ctx->v,ctx->seed_length,block,ctx->hash_length);
    hsecure_zero(block,sizeof(block));
    hhash_drbg_add(ctx->v,ctx->seed_length,ctx->c,ctx->seed_length);
    hkdf_common_store32(counter,(uint32_t)ctx->reseed_counter);
    hhash_drbg_add(ctx->v,ctx->seed_length,counter,sizeof(counter));
    hsecure_zero(counter,sizeof(counter));
    ctx->reseed_counter++;
    return 0;
}

int hhash_drbg_set_reseed_interval(hhash_drbg_context_t *ctx,uint64_t interval)
{
    if(ctx==NULL || interval==0 || interval>HHASH_DRBG_RESEED_INTERVAL)
    {
        return -1;
    }
    ctx->reseed_interval=interval;
    return 0;
}

void hhash_drbg_cleanup(hhash_drbg_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hsecure_zero(ctx,sizeof(*ctx));
    }
}
