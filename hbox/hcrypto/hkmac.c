/***************************************************************
 * Name:      hkmac.c
 * Purpose:   实现hkmac接口（NIST SP 800-185）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hkmac.h"
#include "string.h"
#include "hsecurezero.h"

#define HKMAC_MAX_BLOCK_SIZE HCSHAKE128_BLOCK_SIZE

static size_t hkmac_left_encode(uint64_t value,uint8_t output[9])
{
    size_t bytes=1;
    while((bytes<8) && ((value>>(8*bytes))!=0))
    {
        bytes++;
    }
    output[0]=(uint8_t)bytes;
    for(size_t i=0; i<bytes; i++)
    {
        output[1+i]=(uint8_t)(value>>(8*(bytes-1-i)));
    }
    return bytes+1;
}

static size_t hkmac_right_encode(uint64_t value,uint8_t output[9])
{
    size_t bytes=1;
    while((bytes<8) && ((value>>(8*bytes))!=0))
    {
        bytes++;
    }
    for(size_t i=0; i<bytes; i++)
    {
        output[i]=(uint8_t)(value>>(8*(bytes-1-i)));
    }
    output[bytes]=(uint8_t)bytes;
    return bytes+1;
}

static int hkmac_absorb_zeros(hcshake_context_t *cshake,size_t length)
{
    static const uint8_t zeros[HKMAC_MAX_BLOCK_SIZE]= {0};
    while(length>0)
    {
        size_t current=length;
        if(current>sizeof(zeros))
        {
            current=sizeof(zeros);
        }
        int ret=hcshake128_update(cshake,zeros,current);
        if(ret!=0)
        {
            return ret;
        }
        length-=current;
    }
    return 0;
}

static int hkmac_absorb_key(hcshake_context_t *cshake,size_t rate,const uint8_t *key,size_t key_length)
{
    uint8_t header[9];
    size_t written=0;
    size_t header_length=hkmac_left_encode(rate,header);
    int ret=hcshake128_update(cshake,header,header_length);
    written+=header_length;
    if(ret==0)
    {
        header_length=hkmac_left_encode((uint64_t)key_length*8,header);
        ret=hcshake128_update(cshake,header,header_length);
        written+=header_length;
    }
    if((ret==0) && (key_length>0))
    {
        ret=hcshake128_update(cshake,key,key_length);
        written+=key_length;
    }
    if(ret==0)
    {
        size_t padding=(rate-(written%rate))%rate;
        ret=hkmac_absorb_zeros(cshake,padding);
    }
    return ret;
}

static int hkmac_starts(hkmac_context_t *ctx,size_t rate,const uint8_t *key,size_t key_length,const uint8_t *custom,size_t custom_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if((key==NULL) && (key_length>0))
    {
        return -1;
    }
    if((custom==NULL) && (custom_length>0))
    {
        return -1;
    }
    if(key_length>(SIZE_MAX/8))
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    ctx->rate=rate;
    static const uint8_t name[]="KMAC";
    int ret=0;
    if(rate==HCSHAKE128_BLOCK_SIZE)
    {
        ret=hcshake128_starts(&ctx->cshake,name,sizeof(name)-1,custom,custom_length);
    }
    else
    {
        ret=hcshake256_starts(&ctx->cshake,name,sizeof(name)-1,custom,custom_length);
    }
    if(ret==0)
    {
        ret=hkmac_absorb_key(&ctx->cshake,rate,key,key_length);
    }
    if(ret!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return ret;
    }
    ctx->started=true;
    return 0;
}

static int hkmac_update(hkmac_context_t *ctx,const uint8_t *input,size_t input_length)
{
    if((ctx==NULL) || (!ctx->started))
    {
        return -1;
    }
    return hcshake128_update(&ctx->cshake,input,input_length);
}

static int hkmac_finish(hkmac_context_t *ctx,uint8_t *output,size_t output_length)
{
    if((ctx==NULL) || (!ctx->started))
    {
        return -1;
    }
    if((output==NULL) && (output_length>0))
    {
        return -1;
    }
    if(output_length>(SIZE_MAX/8))
    {
        return -1;
    }
    uint8_t encoded[9];
    size_t encoded_length=hkmac_right_encode((uint64_t)output_length*8,encoded);
    int ret=hcshake128_update(&ctx->cshake,encoded,encoded_length);
    if(ret==0)
    {
        ret=hcshake128_finish(&ctx->cshake,output,output_length);
    }
    hsecure_zero(encoded,sizeof(encoded));
    hsecure_zero(ctx,sizeof(*ctx));
    return ret;
}

static int hkmac_one_shot(size_t rate,const uint8_t *key,size_t key_length,const uint8_t *input,size_t input_length,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t output_length)
{
    hkmac_context_t ctx;
    int ret=hkmac_starts(&ctx,rate,key,key_length,custom,custom_length);
    if(ret==0)
    {
        ret=hkmac_update(&ctx,input,input_length);
    }
    if(ret==0)
    {
        ret=hkmac_finish(&ctx,output,output_length);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

int hkmac128_starts(hkmac_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *custom,size_t custom_length)
{
    return hkmac_starts(ctx,HCSHAKE128_BLOCK_SIZE,key,key_length,custom,custom_length);
}

int hkmac128_update(hkmac_context_t *ctx,const uint8_t *input,size_t input_length)
{
    return hkmac_update(ctx,input,input_length);
}

int hkmac128_finish(hkmac_context_t *ctx,uint8_t *output,size_t output_length)
{
    return hkmac_finish(ctx,output,output_length);
}

int hkmac128(const uint8_t *key,size_t key_length,const uint8_t *input,size_t input_length,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t output_length)
{
    return hkmac_one_shot(HCSHAKE128_BLOCK_SIZE,key,key_length,input,input_length,custom,custom_length,output,output_length);
}

int hkmac256_starts(hkmac_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *custom,size_t custom_length)
{
    return hkmac_starts(ctx,HCSHAKE256_BLOCK_SIZE,key,key_length,custom,custom_length);
}

int hkmac256_update(hkmac_context_t *ctx,const uint8_t *input,size_t input_length)
{
    return hkmac_update(ctx,input,input_length);
}

int hkmac256_finish(hkmac_context_t *ctx,uint8_t *output,size_t output_length)
{
    return hkmac_finish(ctx,output,output_length);
}

int hkmac256(const uint8_t *key,size_t key_length,const uint8_t *input,size_t input_length,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t output_length)
{
    return hkmac_one_shot(HCSHAKE256_BLOCK_SIZE,key,key_length,input,input_length,custom,custom_length,output,output_length);
}
