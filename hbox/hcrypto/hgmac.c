/***************************************************************
 * Name:      hgmac.c
 * Purpose:   实现hgmac接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hgmac.h"
#include "haead.h"
#include "string.h"
#include "hsecurezero.h"

static void hgmac_ghash_block(uint8_t y[HGMAC_BLOCK_SIZE],const uint8_t h[HGMAC_BLOCK_SIZE],const uint8_t block[HGMAC_BLOCK_SIZE])
{
    uint8_t input[HGMAC_BLOCK_SIZE];
    for(size_t i=0; i<HGMAC_BLOCK_SIZE; i++)
    {
        input[i]=(uint8_t)(y[i]^block[i]);
    }
    memcpy(y,input,sizeof(input));
    haead_gf_mul(y,h);
    hsecure_zero(input,sizeof(input));
}

static void hgmac_compute_j0(const uint8_t h[HGMAC_BLOCK_SIZE],const uint8_t *iv,size_t iv_length,uint8_t j0[HGMAC_BLOCK_SIZE])
{
    if(iv_length==12)
    {
        memcpy(j0,iv,12);
        j0[12]=0;
        j0[13]=0;
        j0[14]=0;
        j0[15]=1;
        return;
    }
    uint8_t y[HGMAC_BLOCK_SIZE]= {0};
    haead_ghash_update(y,h,iv,iv_length);
    uint8_t length_block[HGMAC_BLOCK_SIZE]= {0};
    haead_ghash_length_block(length_block,0,(uint64_t)iv_length*8);
    hgmac_ghash_block(y,h,length_block);
    memcpy(j0,y,sizeof(y));
    hsecure_zero(y,sizeof(y));
    hsecure_zero(length_block,sizeof(length_block));
}

int hgmac_starts(hgmac_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *iv,size_t iv_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if((key==NULL) || (iv==NULL) || (iv_length==0))
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    int bits=0;
    switch(key_length)
    {
    case 16:
        bits=128;
        break;
    case 24:
        bits=192;
        break;
    case 32:
        bits=256;
        break;
    default:
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    if(haes_set_encrypt_key(key,bits,&ctx->key)!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    uint8_t zero[HGMAC_BLOCK_SIZE]= {0};
    haes_encrypt(zero,ctx->h,&ctx->key);
    hgmac_compute_j0(ctx->h,iv,iv_length,ctx->j0);
    ctx->initialized=true;
    return 0;
}

int hgmac_update(hgmac_context_t *ctx,const uint8_t *aad,size_t aad_length)
{
    if((ctx==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    if((aad==NULL) && (aad_length>0))
    {
        return -1;
    }
    if((uint64_t)aad_length > (UINT64_MAX/8-ctx->aad_length))
    {
        return -1;
    }
    ctx->aad_length+=(uint64_t)aad_length;
    while(aad_length>0)
    {
        if((ctx->used==0) && (aad_length>=HGMAC_BLOCK_SIZE))
        {
            hgmac_ghash_block(ctx->y,ctx->h,aad);
            aad+=HGMAC_BLOCK_SIZE;
            aad_length-=HGMAC_BLOCK_SIZE;
            continue;
        }
        size_t copy=HGMAC_BLOCK_SIZE-ctx->used;
        if(copy>aad_length)
        {
            copy=aad_length;
        }
        memcpy(&ctx->buffer[ctx->used],aad,copy);
        ctx->used+=copy;
        aad+=copy;
        aad_length-=copy;
        if(ctx->used==HGMAC_BLOCK_SIZE)
        {
            hgmac_ghash_block(ctx->y,ctx->h,ctx->buffer);
            ctx->used=0;
        }
    }
    return 0;
}

int hgmac_finish(hgmac_context_t *ctx,hgmac_tag_t tag)
{
    if((ctx==NULL) || (tag==NULL) || (!ctx->initialized))
    {
        if(tag!=NULL)
        {
            hsecure_zero(tag,HGMAC_TAG_SIZE);
        }
        return -1;
    }
    if(ctx->used>0)
    {
        memset(&ctx->buffer[ctx->used],0,HGMAC_BLOCK_SIZE-ctx->used);
        hgmac_ghash_block(ctx->y,ctx->h,ctx->buffer);
        ctx->used=0;
    }
    uint8_t length_block[HGMAC_BLOCK_SIZE]= {0};
    haead_ghash_length_block(length_block,ctx->aad_length*8,0);
    hgmac_ghash_block(ctx->y,ctx->h,length_block);
    uint8_t tag_mask[HGMAC_BLOCK_SIZE];
    haes_encrypt(ctx->j0,tag_mask,&ctx->key);
    for(size_t i=0; i<HGMAC_BLOCK_SIZE; i++)
    {
        tag[i]=(uint8_t)(ctx->y[i]^tag_mask[i]);
    }
    hsecure_zero(length_block,sizeof(length_block));
    hsecure_zero(tag_mask,sizeof(tag_mask));
    hsecure_zero(ctx,sizeof(*ctx));
    return 0;
}

int hgmac(const uint8_t *key,size_t key_length,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,hgmac_tag_t tag)
{
    if(tag==NULL)
    {
        return -1;
    }
    hgmac_context_t ctx;
    int ret=hgmac_starts(&ctx,key,key_length,iv,iv_length);
    if(ret==0)
    {
        ret=hgmac_update(&ctx,aad,aad_length);
    }
    if(ret==0)
    {
        ret=hgmac_finish(&ctx,tag);
    }
    if(ret!=0)
    {
        hsecure_zero(tag,HGMAC_TAG_SIZE);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}
