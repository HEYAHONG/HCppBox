/***************************************************************
 * Name:      hctrdrbg.c
 * Purpose:   实现CTR-DRBG接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hctrdrbg.h"
#include "hsecurezero.h"
#include "string.h"

#define HCTR_DRBG_MAX_SEED_LENGTH  (32+HAES_BLOCK_SIZE)
#define HCTR_DRBG_MAX_CHAIN_COUNT  3

static void hctr_drbg_store32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

static void hctr_drbg_inc(uint8_t v[HAES_BLOCK_SIZE])
{
    size_t i=HAES_BLOCK_SIZE;
    while(i>0)
    {
        i--;
        v[i]++;
        if(v[i]!=0)
        {
            break;
        }
    }
}

static int hctr_drbg_key_length(int key_bits,size_t *key_length)
{
    switch(key_bits)
    {
    case 128:
        *key_length=16;
        return 0;
    case 192:
        *key_length=24;
        return 0;
    case 256:
        *key_length=32;
        return 0;
    default:
        return -1;
    }
}

static int hctr_drbg_check_input(const uint8_t *input,size_t input_length)
{
    return (input==NULL && input_length!=0) ? -1 : 0;
}

static void hctr_drbg_bcc_process(uint8_t *cv,size_t chain_count,const haes_key_t *schedule,const uint8_t block[HAES_BLOCK_SIZE])
{
    uint8_t temp[HAES_BLOCK_SIZE];
    size_t chain_index=0;
    for(chain_index=0; chain_index<chain_count; chain_index++)
    {
        size_t i=0;
        for(i=0; i<HAES_BLOCK_SIZE; i++)
        {
            temp[i]=cv[chain_index*HAES_BLOCK_SIZE+i]^block[i];
        }
        haes_encrypt(temp,cv+chain_index*HAES_BLOCK_SIZE,schedule);
    }
    hsecure_zero(temp,sizeof(temp));
}

static void hctr_drbg_bcc_feed(uint8_t *cv,size_t chain_count,const haes_key_t *schedule,const uint8_t *input,size_t input_length,uint8_t block[HAES_BLOCK_SIZE],size_t *block_length)
{
    while(input_length>0)
    {
        size_t copy_length=HAES_BLOCK_SIZE-*block_length;
        if(copy_length>input_length)
        {
            copy_length=input_length;
        }
        memcpy(block+*block_length,input,copy_length);
        *block_length+=copy_length;
        input+=copy_length;
        input_length-=copy_length;
        if(*block_length==HAES_BLOCK_SIZE)
        {
            hctr_drbg_bcc_process(cv,chain_count,schedule,block);
            *block_length=0;
        }
    }
}

static int hctr_drbg_df(const hctr_drbg_context_t *ctx,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length,uint8_t *output)
{
    static const uint8_t df_key[32]=
    {
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
        0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
        0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F
    };
    uint8_t header[8];
    uint8_t cv[HCTR_DRBG_MAX_SEED_LENGTH];
    uint8_t block[HAES_BLOCK_SIZE];
    uint8_t temp[HCTR_DRBG_MAX_SEED_LENGTH];
    uint8_t x[HAES_BLOCK_SIZE];
    uint8_t key[32];
    uint8_t padding_byte=0x80;
    uint8_t zeros[HAES_BLOCK_SIZE];
    size_t block_length=0;
    size_t chain_count=0;
    size_t chain_index=0;
    size_t offset=0;
    uint64_t total_length=0;
    haes_key_t df_schedule;
    haes_key_t expand_schedule;
    int ret=-1;

    if(ctx==NULL || ctx->seed_length>HCTR_DRBG_MAX_SEED_LENGTH || ctx->key_length>sizeof(key))
    {
        return -1;
    }
    if(hctr_drbg_check_input(in1,in1_length)!=0 || hctr_drbg_check_input(in2,in2_length)!=0 || hctr_drbg_check_input(in3,in3_length)!=0)
    {
        return -1;
    }
    total_length=(uint64_t)in1_length+(uint64_t)in2_length+(uint64_t)in3_length;
    if(total_length>0xFFFFFFFFu)
    {
        return -1;
    }

    chain_count=(ctx->key_length==16)?2:HCTR_DRBG_MAX_CHAIN_COUNT;
    memset(cv,0,sizeof(cv));
    memset(block,0,sizeof(block));
    if(haes_set_encrypt_key(df_key,ctx->key_bits,&df_schedule)!=0)
    {
        goto cleanup;
    }
    for(chain_index=0; chain_index<chain_count; chain_index++)
    {
        memset(block,0,sizeof(block));
        hctr_drbg_store32(block,(uint32_t)chain_index);
        haes_encrypt(block,cv+chain_index*HAES_BLOCK_SIZE,&df_schedule);
    }

    hctr_drbg_store32(header,(uint32_t)total_length);
    hctr_drbg_store32(header+4,(uint32_t)ctx->seed_length);
    hctr_drbg_bcc_feed(cv,chain_count,&df_schedule,header,sizeof(header),block,&block_length);
    hctr_drbg_bcc_feed(cv,chain_count,&df_schedule,in1,in1_length,block,&block_length);
    hctr_drbg_bcc_feed(cv,chain_count,&df_schedule,in2,in2_length,block,&block_length);
    hctr_drbg_bcc_feed(cv,chain_count,&df_schedule,in3,in3_length,block,&block_length);
    hctr_drbg_bcc_feed(cv,chain_count,&df_schedule,&padding_byte,1,block,&block_length);
    memset(zeros,0,sizeof(zeros));
    if(block_length!=0)
    {
        hctr_drbg_bcc_feed(cv,chain_count,&df_schedule,zeros,HAES_BLOCK_SIZE-block_length,block,&block_length);
    }

    memcpy(key,cv,ctx->key_length);
    memcpy(x,cv+ctx->key_length,sizeof(x));
    if(haes_set_encrypt_key(key,ctx->key_bits,&expand_schedule)!=0)
    {
        goto cleanup;
    }
    haes_encrypt(x,temp,&expand_schedule);
    for(offset=HAES_BLOCK_SIZE; offset<ctx->seed_length; offset+=HAES_BLOCK_SIZE)
    {
        haes_encrypt(temp+offset-HAES_BLOCK_SIZE,temp+offset,&expand_schedule);
    }
    memcpy(output,temp,ctx->seed_length);
    ret=0;

cleanup:
    hsecure_zero(header,sizeof(header));
    hsecure_zero(cv,sizeof(cv));
    hsecure_zero(block,sizeof(block));
    hsecure_zero(temp,sizeof(temp));
    hsecure_zero(x,sizeof(x));
    hsecure_zero(key,sizeof(key));
    hsecure_zero(zeros,sizeof(zeros));
    hsecure_zero(&df_schedule,sizeof(df_schedule));
    hsecure_zero(&expand_schedule,sizeof(expand_schedule));
    return ret;
}

static int hctr_drbg_make_seed(const hctr_drbg_context_t *ctx,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length,uint8_t seed[HCTR_DRBG_MAX_SEED_LENGTH])
{
    if(ctx->use_df)
    {
        return hctr_drbg_df(ctx,in1,in1_length,in2,in2_length,in3,in3_length,seed);
    }
    else
    {
        const uint8_t *inputs[3]= {in1,in2,in3};
        size_t input_lengths[3]= {in1_length,in2_length,in3_length};
        size_t input_index=0;
        memset(seed,0,ctx->seed_length);
        for(input_index=0; input_index<3; input_index++)
        {
            size_t i=0;
            if(input_lengths[input_index]>ctx->seed_length)
            {
                return -1;
            }
            if(input_lengths[input_index]!=0 && inputs[input_index]==NULL)
            {
                return -1;
            }
            for(i=0; i<input_lengths[input_index]; i++)
            {
                seed[i]^=inputs[input_index][i];
            }
        }
        return 0;
    }
}

static int hctr_drbg_update(hctr_drbg_context_t *ctx,const uint8_t *provided_data,size_t provided_data_length)
{
    uint8_t temp[HCTR_DRBG_MAX_SEED_LENGTH];
    haes_key_t schedule;
    size_t offset=0;
    size_t i=0;
    if(ctx==NULL || provided_data_length>ctx->seed_length)
    {
        return -1;
    }
    if(hctr_drbg_check_input(provided_data,provided_data_length)!=0)
    {
        return -1;
    }
    memset(temp,0,sizeof(temp));
    if(haes_set_encrypt_key(ctx->key,ctx->key_bits,&schedule)!=0)
    {
        hsecure_zero(&schedule,sizeof(schedule));
        return -1;
    }
    for(offset=0; offset<ctx->seed_length; offset+=HAES_BLOCK_SIZE)
    {
        hctr_drbg_inc(ctx->v);
        haes_encrypt(ctx->v,temp+offset,&schedule);
    }
    for(i=0; i<provided_data_length; i++)
    {
        temp[i]^=provided_data[i];
    }
    memcpy(ctx->key,temp,ctx->key_length);
    memcpy(ctx->v,temp+ctx->key_length,HAES_BLOCK_SIZE);
    hsecure_zero(temp,sizeof(temp));
    hsecure_zero(&schedule,sizeof(schedule));
    return 0;
}

int hctr_drbg_instantiate(hctr_drbg_context_t *ctx,int key_bits,bool use_df,const uint8_t *entropy,size_t entropy_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *personalization,size_t personalization_length)
{
    uint8_t seed[HCTR_DRBG_MAX_SEED_LENGTH];
    size_t key_length=0;
    int ret=-1;
    if(ctx==NULL || entropy==NULL || entropy_length==0 || hctr_drbg_key_length(key_bits,&key_length)!=0)
    {
        return -1;
    }
    if(entropy_length<key_length)
    {
        //熵输入长度不得低于安全强度(key_bits/8)
        return -1;
    }
    if(hctr_drbg_check_input(nonce,nonce_length)!=0 || hctr_drbg_check_input(personalization,personalization_length)!=0)
    {
        return -1;
    }
    hctr_drbg_cleanup(ctx);
    ctx->use_df=use_df;
    ctx->key_bits=key_bits;
    ctx->key_length=key_length;
    ctx->seed_length=key_length+HAES_BLOCK_SIZE;
    ctx->reseed_interval=HCTR_DRBG_RESEED_INTERVAL;
    if(!ctx->use_df && (entropy_length!=ctx->seed_length || nonce_length!=0))
    {
        goto cleanup;
    }
    memset(seed,0,sizeof(seed));
    if(hctr_drbg_make_seed(ctx,entropy,entropy_length,nonce,nonce_length,personalization,personalization_length,seed)!=0)
    {
        goto cleanup;
    }
    if(hctr_drbg_update(ctx,seed,ctx->seed_length)!=0)
    {
        goto cleanup;
    }
    ctx->reseed_counter=1;
    ctx->initialized=true;
    ret=0;

cleanup:
    hsecure_zero(seed,sizeof(seed));
    if(ret!=0)
    {
        hctr_drbg_cleanup(ctx);
    }
    return ret;
}

int hctr_drbg_reseed(hctr_drbg_context_t *ctx,const uint8_t *entropy,size_t entropy_length,const uint8_t *additional,size_t additional_length)
{
    uint8_t seed[HCTR_DRBG_MAX_SEED_LENGTH];
    int ret=-1;
    if(ctx==NULL || !ctx->initialized || entropy==NULL || entropy_length==0)
    {
        return -1;
    }
    if(entropy_length<ctx->key_length)
    {
        //熵输入长度不得低于安全强度(key_bits/8)
        return -1;
    }
    if(hctr_drbg_check_input(additional,additional_length)!=0)
    {
        return -1;
    }
    if(!ctx->use_df && entropy_length!=ctx->seed_length)
    {
        return -1;
    }
    memset(seed,0,sizeof(seed));
    if(hctr_drbg_make_seed(ctx,entropy,entropy_length,additional,additional_length,NULL,0,seed)!=0)
    {
        goto cleanup;
    }
    if(hctr_drbg_update(ctx,seed,ctx->seed_length)!=0)
    {
        goto cleanup;
    }
    ctx->reseed_counter=1;
    ret=0;

cleanup:
    hsecure_zero(seed,sizeof(seed));
    return ret;
}

int hctr_drbg_generate(hctr_drbg_context_t *ctx,uint8_t *output,size_t output_length,const uint8_t *additional,size_t additional_length)
{
    uint8_t seed[HCTR_DRBG_MAX_SEED_LENGTH];
    uint8_t block[HAES_BLOCK_SIZE];
    haes_key_t schedule;
    size_t offset=0;
    bool has_additional=false;
    int ret=-1;
    if(ctx==NULL || !ctx->initialized || output==NULL || output_length==0 || output_length>HCTR_DRBG_MAX_OUTPUT_LENGTH)
    {
        return -1;
    }
    if(hctr_drbg_check_input(additional,additional_length)!=0)
    {
        return -1;
    }
    if(ctx->reseed_counter>ctx->reseed_interval)
    {
        return -2;
    }
    memset(seed,0,sizeof(seed));
    if(additional_length!=0)
    {
        has_additional=true;
        if(hctr_drbg_make_seed(ctx,additional,additional_length,NULL,0,NULL,0,seed)!=0)
        {
            goto cleanup;
        }
        if(hctr_drbg_update(ctx,seed,ctx->seed_length)!=0)
        {
            goto cleanup;
        }
    }
    if(haes_set_encrypt_key(ctx->key,ctx->key_bits,&schedule)!=0)
    {
        goto cleanup;
    }
    while(offset<output_length)
    {
        size_t copy_length=output_length-offset;
        if(copy_length>HAES_BLOCK_SIZE)
        {
            copy_length=HAES_BLOCK_SIZE;
        }
        hctr_drbg_inc(ctx->v);
        haes_encrypt(ctx->v,block,&schedule);
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
    }
    hsecure_zero(&schedule,sizeof(schedule));
    if(hctr_drbg_update(ctx,has_additional?seed:NULL,has_additional?ctx->seed_length:0)!=0)
    {
        goto cleanup;
    }
    ctx->reseed_counter++;
    ret=0;

cleanup:
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(block,sizeof(block));
    return ret;
}

int hctr_drbg_set_reseed_interval(hctr_drbg_context_t *ctx,uint64_t interval)
{
    if(ctx==NULL || interval==0 || interval>HCTR_DRBG_RESEED_INTERVAL)
    {
        return -1;
    }
    ctx->reseed_interval=interval;
    return 0;
}

void hctr_drbg_cleanup(hctr_drbg_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hsecure_zero(ctx,sizeof(*ctx));
    }
}
