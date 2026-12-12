/***************************************************************
 * Name:      hkt.c
 * Purpose:   实现hkt接口（KangarooTwelve，RFC 9861）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hkt.h"
#include "string.h"

#define HKT_DOMAIN_SINGLE_NODE          0x07
#define HKT_DOMAIN_FINAL_NODE           0x06
#define HKT_DOMAIN_INTERMEDIATE_NODE    0x0B

static size_t hkt_length_encode(size_t value,uint8_t output[sizeof(size_t)+1])
{
    size_t bytes=0;
    size_t temp=value;
    while(temp>0)
    {
        bytes++;
        temp>>=8;
    }
    for(size_t i=0; i<bytes; i++)
    {
        output[bytes-i-1]=(uint8_t)(value>>(8*i));
    }
    output[bytes]=(uint8_t)bytes;
    return bytes+1;
}

static size_t hkt_rate(unsigned int bitlen)
{
    return (bitlen==128)?HKT128_BLOCK_SIZE:HKT256_BLOCK_SIZE;
}

static size_t hkt_cv_length(unsigned int bitlen)
{
    return (bitlen==128)?32:64;
}

static int hkt_start_tree(hkt_context_t *ctx)
{
    static const uint8_t marker[8]= {0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
    if(ctx->tree_started)
    {
        return 0;
    }
    ctx->root.pad=HKT_DOMAIN_FINAL_NODE;
    int ret=hkeccak_sponge_absorb(&ctx->root,marker,sizeof(marker));
    if(ret==0)
    {
        ret=hkeccak_sponge_init(&ctx->leaf,hkt_rate(ctx->bitlen),HKT_DOMAIN_INTERMEDIATE_NODE,12);
    }
    if(ret==0)
    {
        ctx->tree_started=true;
        ctx->chunk_length=0;
    }
    return ret;
}

static int hkt_finish_leaf(hkt_context_t *ctx)
{
    uint8_t cv[64];
    size_t cv_length=hkt_cv_length(ctx->bitlen);
    int ret=hkeccak_sponge_squeeze(&ctx->leaf,cv,cv_length);
    if(ret==0)
    {
        ret=hkeccak_sponge_absorb(&ctx->root,cv,cv_length);
    }
    if(ret==0)
    {
        ctx->cv_count++;
        ctx->chunk_length=0;
        ret=hkeccak_sponge_init(&ctx->leaf,hkt_rate(ctx->bitlen),HKT_DOMAIN_INTERMEDIATE_NODE,12);
    }
    memset(cv,0,sizeof(cv));
    return ret;
}

static int hkt_absorb_s(hkt_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL || ctx->finalized)
    {
        return -1;
    }
    if(ilen==0)
    {
        return 0;
    }
    if(input==NULL)
    {
        return -1;
    }
    while(ilen>0)
    {
        if(!ctx->tree_started && ctx->chunk_length==HKT_CHUNK_SIZE)
        {
            int ret=hkt_start_tree(ctx);
            if(ret!=0)
            {
                return ret;
            }
        }
        size_t left=HKT_CHUNK_SIZE-ctx->chunk_length;
        size_t copy=(ilen<left)?ilen:left;
        int ret=hkeccak_sponge_absorb(ctx->tree_started?&ctx->leaf:&ctx->root,input,copy);
        if(ret!=0)
        {
            return ret;
        }
        ctx->chunk_length+=copy;
        input+=copy;
        ilen-=copy;
        if(ctx->tree_started && ctx->chunk_length==HKT_CHUNK_SIZE)
        {
            ret=hkt_finish_leaf(ctx);
            if(ret!=0)
            {
                return ret;
            }
        }
    }
    return 0;
}

static int hkt_starts(hkt_context_t *ctx,unsigned int bitlen,const uint8_t *custom,size_t custom_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(custom_length>HKT_MAX_CUSTOMIZATION)
    {
        return -1;
    }
    if(custom_length>0 && custom==NULL)
    {
        return -1;
    }
    memset(ctx,0,sizeof(hkt_context_t));
    ctx->bitlen=bitlen;
    if(custom_length>0)
    {
        memcpy(ctx->custom,custom,custom_length);
    }
    ctx->custom_length=custom_length;
    return hkeccak_sponge_init(&ctx->root,hkt_rate(bitlen),HKT_DOMAIN_SINGLE_NODE,12);
}

static int hkt_final_absorb(hkt_context_t *ctx)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(ctx->finalized)
    {
        return 0;
    }
    uint8_t encoded[sizeof(size_t)+1];
    size_t encoded_length=hkt_length_encode(ctx->custom_length,encoded);
    int ret=hkt_absorb_s(ctx,ctx->custom,ctx->custom_length);
    if(ret==0)
    {
        ret=hkt_absorb_s(ctx,encoded,encoded_length);
    }
    if(ret==0 && ctx->tree_started)
    {
        if(ctx->chunk_length>0)
        {
            ret=hkt_finish_leaf(ctx);
        }
        if(ret==0)
        {
            encoded_length=hkt_length_encode(ctx->cv_count,encoded);
            ret=hkeccak_sponge_absorb(&ctx->root,encoded,encoded_length);
        }
        if(ret==0)
        {
            static const uint8_t suffix[2]= {0xFF,0xFF};
            ret=hkeccak_sponge_absorb(&ctx->root,suffix,sizeof(suffix));
        }
    }
    if(ret==0)
    {
        ctx->finalized=true;
    }
    return ret;
}

static int hkt_update(hkt_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hkt_absorb_s(ctx,input,ilen);
}

static int hkt_finish(hkt_context_t *ctx,uint8_t *output,size_t olen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    int ret=hkt_final_absorb(ctx);
    if(ret==0)
    {
        ret=hkeccak_sponge_finish(&ctx->root);
    }
    if(ret==0)
    {
        ret=hkeccak_sponge_squeeze(&ctx->root,output,olen);
    }
    return ret;
}

static int hkt_one_shot(unsigned int bitlen,const uint8_t *input,size_t ilen,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t olen)
{
    if(olen>0 && output==NULL)
    {
        return -1;
    }
    hkt_context_t ctx;
    int ret=hkt_starts(&ctx,bitlen,custom,custom_length);
    if(ret==0)
    {
        ret=hkt_update(&ctx,input,ilen);
    }
    if(ret==0)
    {
        ret=hkt_finish(&ctx,output,olen);
    }
    return ret;
}

int hkt128_starts(hkt_context_t *ctx,const uint8_t *custom,size_t custom_length)
{
    return hkt_starts(ctx,128,custom,custom_length);
}

int hkt128_update(hkt_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hkt_update(ctx,input,ilen);
}

int hkt128_finish(hkt_context_t *ctx,uint8_t *output,size_t olen)
{
    return hkt_finish(ctx,output,olen);
}

int hkt128(const uint8_t *input,size_t ilen,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t olen)
{
    return hkt_one_shot(128,input,ilen,custom,custom_length,output,olen);
}

int hkt256_starts(hkt_context_t *ctx,const uint8_t *custom,size_t custom_length)
{
    return hkt_starts(ctx,256,custom,custom_length);
}

int hkt256_update(hkt_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hkt_update(ctx,input,ilen);
}

int hkt256_finish(hkt_context_t *ctx,uint8_t *output,size_t olen)
{
    return hkt_finish(ctx,output,olen);
}

int hkt256(const uint8_t *input,size_t ilen,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t olen)
{
    return hkt_one_shot(256,input,ilen,custom,custom_length,output,olen);
}
