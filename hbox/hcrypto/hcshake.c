/***************************************************************
 * Name:      hcshake.c
 * Purpose:   实现hcshake接口（NIST SP 800-185）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hcshake.h"

static size_t hcshake_left_encode(size_t value,uint8_t output[9])
{
    size_t bytes=1;
    size_t temp=value;
    while(temp>0xFF)
    {
        bytes++;
        temp>>=8;
    }
    output[0]=(uint8_t)bytes;
    for(size_t i=0; i<bytes; i++)
    {
        output[1+i]=(uint8_t)(value>>(8*(bytes-1-i)));
    }
    return bytes+1;
}

static int hcshake_absorb_encode_string(hkeccak_sponge_t *sponge,const uint8_t *data,size_t length)
{
    uint8_t header[9];
    size_t header_length=hcshake_left_encode(length*8,header);
    int ret=hkeccak_sponge_absorb(sponge,header,header_length);
    if(ret==0 && length>0)
    {
        ret=hkeccak_sponge_absorb(sponge,data,length);
    }
    return ret;
}

static int hcshake_starts(hcshake_context_t *ctx,size_t rate,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if((nlen>0 && n==NULL) || (slen>0 && s==NULL))
    {
        return -1;
    }
    if(nlen>(SIZE_MAX/8) || slen>(SIZE_MAX/8))
    {
        return -1;
    }
    uint8_t pad=(nlen==0 && slen==0)?0x1F:0x04;
    int ret=hkeccak_sponge_init(&ctx->sponge,rate,pad,24);
    if(ret!=0)
    {
        return ret;
    }
    if(nlen==0 && slen==0)
    {
        return 0;
    }
    uint8_t header[9];
    size_t written=0;
    size_t header_length=hcshake_left_encode(rate,header);
    ret=hkeccak_sponge_absorb(&ctx->sponge,header,header_length);
    written+=header_length;
    if(ret==0)
    {
        ret=hcshake_absorb_encode_string(&ctx->sponge,n,nlen);
        written+=hcshake_left_encode(nlen*8,header)+nlen;
    }
    if(ret==0)
    {
        ret=hcshake_absorb_encode_string(&ctx->sponge,s,slen);
        written+=hcshake_left_encode(slen*8,header)+slen;
    }
    if(ret==0)
    {
        static const uint8_t zeros[HCSHAKE128_BLOCK_SIZE]= {0};
        size_t padding=(rate-(written%rate))%rate;
        ret=hkeccak_sponge_absorb(&ctx->sponge,zeros,padding);
    }
    return ret;
}

static int hcshake_update(hcshake_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hkeccak_sponge_absorb((ctx==NULL)?NULL:&ctx->sponge,input,ilen);
}

static int hcshake_finish(hcshake_context_t *ctx,uint8_t *output,size_t olen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    int ret=hkeccak_sponge_finish(&ctx->sponge);
    if(ret==0)
    {
        ret=hkeccak_sponge_squeeze(&ctx->sponge,output,olen);
    }
    return ret;
}

static int hcshake_one_shot(size_t rate,const uint8_t *input,size_t ilen,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen,uint8_t *output,size_t olen)
{
    if(olen>0 && output==NULL)
    {
        return -1;
    }
    hcshake_context_t ctx;
    int ret=hcshake_starts(&ctx,rate,n,nlen,s,slen);
    if(ret==0)
    {
        ret=hcshake_update(&ctx,input,ilen);
    }
    if(ret==0)
    {
        ret=hcshake_finish(&ctx,output,olen);
    }
    return ret;
}

int hcshake128_starts(hcshake_context_t *ctx,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen)
{
    return hcshake_starts(ctx,HCSHAKE128_BLOCK_SIZE,n,nlen,s,slen);
}

int hcshake128_update(hcshake_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hcshake_update(ctx,input,ilen);
}

int hcshake128_finish(hcshake_context_t *ctx,uint8_t *output,size_t olen)
{
    return hcshake_finish(ctx,output,olen);
}

int hcshake128(const uint8_t *input,size_t ilen,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen,uint8_t *output,size_t olen)
{
    return hcshake_one_shot(HCSHAKE128_BLOCK_SIZE,input,ilen,n,nlen,s,slen,output,olen);
}

int hcshake256_starts(hcshake_context_t *ctx,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen)
{
    return hcshake_starts(ctx,HCSHAKE256_BLOCK_SIZE,n,nlen,s,slen);
}

int hcshake256_update(hcshake_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hcshake_update(ctx,input,ilen);
}

int hcshake256_finish(hcshake_context_t *ctx,uint8_t *output,size_t olen)
{
    return hcshake_finish(ctx,output,olen);
}

int hcshake256(const uint8_t *input,size_t ilen,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen,uint8_t *output,size_t olen)
{
    return hcshake_one_shot(HCSHAKE256_BLOCK_SIZE,input,ilen,n,nlen,s,slen,output,olen);
}
