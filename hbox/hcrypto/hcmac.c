/***************************************************************
 * Name:      hcmac.c
 * Purpose:   实现hcmac接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hcmac.h"
#include "string.h"
#include "hsecurezero.h"

static void hcmac_double(uint8_t block[HCMAC_BLOCK_SIZE])
{
    uint8_t carry=0;
    for(size_t i=HCMAC_BLOCK_SIZE; i>0; i--)
    {
        uint8_t next=(uint8_t)(block[i-1]>>7);
        block[i-1]=(uint8_t)((block[i-1]<<1)|carry);
        carry=next;
    }
    if(carry!=0)
    {
        block[HCMAC_BLOCK_SIZE-1]^=0x87;
    }
}

static void hcmac_process_block(hcmac_context_t *ctx)
{
    uint8_t input[HCMAC_BLOCK_SIZE];
    for(size_t i=0; i<HCMAC_BLOCK_SIZE; i++)
    {
        input[i]=(uint8_t)(ctx->state[i]^ctx->buffer[i]);
    }
    haes_encrypt(input,ctx->state,&ctx->key);
    hsecure_zero(input,sizeof(input));
    memset(ctx->buffer,0,sizeof(ctx->buffer));
    ctx->used=0;
}

int hcmac_starts(hcmac_context_t *ctx,const uint8_t *key,size_t key_len)
{
    if((ctx==NULL) || (key==NULL))
    {
        return -1;
    }
    int bits=0;
    switch(key_len)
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
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    if(haes_set_encrypt_key(key,bits,&ctx->key)!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    uint8_t zero[HCMAC_BLOCK_SIZE]= {0};
    uint8_t l[HCMAC_BLOCK_SIZE];
    haes_encrypt(zero,l,&ctx->key);
    memcpy(ctx->k1,l,sizeof(l));
    hcmac_double(ctx->k1);
    memcpy(ctx->k2,ctx->k1,sizeof(ctx->k1));
    hcmac_double(ctx->k2);
    hsecure_zero(l,sizeof(l));
    ctx->initialized=true;
    return 0;
}

int hcmac_update(hcmac_context_t *ctx,const uint8_t *message,size_t message_len)
{
    if((ctx==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    if((message==NULL) && (message_len>0))
    {
        return -1;
    }
    while(message_len>0)
    {
        if(ctx->used==HCMAC_BLOCK_SIZE)
        {
            hcmac_process_block(ctx);
        }
        size_t copy=HCMAC_BLOCK_SIZE-ctx->used;
        if(copy>message_len)
        {
            copy=message_len;
        }
        memcpy(&ctx->buffer[ctx->used],message,copy);
        ctx->used+=copy;
        message+=copy;
        message_len-=copy;
    }
    return 0;
}

int hcmac_finish(hcmac_context_t *ctx,hcmac_t mac)
{
    if((ctx==NULL) || (mac==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    uint8_t block[HCMAC_BLOCK_SIZE]= {0};
    const uint8_t *subkey=ctx->k2;
    if(ctx->used==HCMAC_BLOCK_SIZE)
    {
        memcpy(block,ctx->buffer,sizeof(block));
        subkey=ctx->k1;
    }
    else
    {
        memcpy(block,ctx->buffer,ctx->used);
        block[ctx->used]=0x80;
    }
    for(size_t i=0; i<HCMAC_BLOCK_SIZE; i++)
    {
        block[i]^=(uint8_t)(subkey[i]^ctx->state[i]);
    }
    haes_encrypt(block,mac,&ctx->key);
    hsecure_zero(block,sizeof(block));
    hsecure_zero(ctx,sizeof(*ctx));
    return 0;
}

int hcmac(const uint8_t *key,size_t key_len,const uint8_t *message,size_t message_len,hcmac_t mac)
{
    if(mac==NULL)
    {
        return -1;
    }
    hcmac_context_t ctx;
    int ret=hcmac_starts(&ctx,key,key_len);
    if(ret==0)
    {
        ret=hcmac_update(&ctx,message,message_len);
    }
    if(ret==0)
    {
        ret=hcmac_finish(&ctx,mac);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

static void hcmac_des3_double(uint8_t block[HCMAC_DES3_BLOCK_SIZE])
{
    uint8_t carry=0;
    for(size_t i=HCMAC_DES3_BLOCK_SIZE; i>0; i--)
    {
        uint8_t next=(uint8_t)(block[i-1]>>7);
        block[i-1]=(uint8_t)((block[i-1]<<1)|carry);
        carry=next;
    }
    if(carry!=0)
    {
        block[HCMAC_DES3_BLOCK_SIZE-1]^=0x1b;
    }
}

static void hcmac_des3_process_block(hcmac_des3_context_t *ctx)
{
    uint8_t input[HCMAC_DES3_BLOCK_SIZE];
    for(size_t i=0; i<HCMAC_DES3_BLOCK_SIZE; i++)
    {
        input[i]=(uint8_t)(ctx->state[i]^ctx->buffer[i]);
    }
    hdes3_encrypt_block(&ctx->key,input,ctx->state);
    hsecure_zero(input,sizeof(input));
    memset(ctx->buffer,0,sizeof(ctx->buffer));
    ctx->used=0;
}

int hcmac_des3_starts(hcmac_des3_context_t *ctx,const uint8_t *key,size_t key_len)
{
    if((ctx==NULL) || (key==NULL) || (key_len!=HCMAC_DES3_KEY_SIZE))
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    if(hdes3_set_key_ede(key,&ctx->key)!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    uint8_t zero[HCMAC_DES3_BLOCK_SIZE]= {0};
    uint8_t l[HCMAC_DES3_BLOCK_SIZE];
    hdes3_encrypt_block(&ctx->key,zero,l);
    memcpy(ctx->k1,l,sizeof(l));
    hcmac_des3_double(ctx->k1);
    memcpy(ctx->k2,ctx->k1,sizeof(ctx->k1));
    hcmac_des3_double(ctx->k2);
    hsecure_zero(l,sizeof(l));
    ctx->initialized=true;
    return 0;
}

int hcmac_des3_update(hcmac_des3_context_t *ctx,const uint8_t *message,size_t message_len)
{
    if((ctx==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    if((message==NULL) && (message_len>0))
    {
        return -1;
    }
    while(message_len>0)
    {
        if(ctx->used==HCMAC_DES3_BLOCK_SIZE)
        {
            hcmac_des3_process_block(ctx);
        }
        size_t copy=HCMAC_DES3_BLOCK_SIZE-ctx->used;
        if(copy>message_len)
        {
            copy=message_len;
        }
        memcpy(&ctx->buffer[ctx->used],message,copy);
        ctx->used+=copy;
        message+=copy;
        message_len-=copy;
    }
    return 0;
}

int hcmac_des3_finish(hcmac_des3_context_t *ctx,hcmac_des3_t mac)
{
    if((ctx==NULL) || (mac==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    uint8_t block[HCMAC_DES3_BLOCK_SIZE]= {0};
    const uint8_t *subkey=ctx->k2;
    if(ctx->used==HCMAC_DES3_BLOCK_SIZE)
    {
        memcpy(block,ctx->buffer,sizeof(block));
        subkey=ctx->k1;
    }
    else
    {
        memcpy(block,ctx->buffer,ctx->used);
        block[ctx->used]=0x80;
    }
    for(size_t i=0; i<HCMAC_DES3_BLOCK_SIZE; i++)
    {
        block[i]^=(uint8_t)(subkey[i]^ctx->state[i]);
    }
    hdes3_encrypt_block(&ctx->key,block,mac);
    hsecure_zero(block,sizeof(block));
    hsecure_zero(ctx,sizeof(*ctx));
    return 0;
}

int hcmac_des3(const uint8_t *key,size_t key_len,const uint8_t *message,size_t message_len,hcmac_des3_t mac)
{
    if(mac==NULL)
    {
        return -1;
    }
    hcmac_des3_context_t ctx;
    int ret=hcmac_des3_starts(&ctx,key,key_len);
    if(ret==0)
    {
        ret=hcmac_des3_update(&ctx,message,message_len);
    }
    if(ret==0)
    {
        ret=hcmac_des3_finish(&ctx,mac);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}
