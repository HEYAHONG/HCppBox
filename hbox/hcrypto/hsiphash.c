/***************************************************************
 * Name:      hsiphash.c
 * Purpose:   实现hsiphash接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsiphash.h"
#include "string.h"
#include "hsecurezero.h"

static uint64_t hsiphash_load64(const uint8_t *data)
{
    uint64_t value=0;
    for(size_t i=0; i<8; i++)
    {
        value|=((uint64_t)data[i])<<(8*i);
    }
    return value;
}

static void hsiphash_store64(uint8_t *data,uint64_t value)
{
    for(size_t i=0; i<8; i++)
    {
        data[i]=(uint8_t)(value>>(8*i));
    }
}

static uint64_t hsiphash_rotl(uint64_t value,unsigned int bits)
{
    return (value<<bits)|(value>>(64-bits));
}

static void hsiphash_round(uint64_t v[4])
{
    v[0]+=v[1];
    v[1]=hsiphash_rotl(v[1],13);
    v[1]^=v[0];
    v[0]=hsiphash_rotl(v[0],32);
    v[2]+=v[3];
    v[3]=hsiphash_rotl(v[3],16);
    v[3]^=v[2];
    v[0]+=v[3];
    v[3]=hsiphash_rotl(v[3],21);
    v[3]^=v[0];
    v[2]+=v[1];
    v[1]=hsiphash_rotl(v[1],17);
    v[1]^=v[2];
    v[2]=hsiphash_rotl(v[2],32);
}

static void hsiphash_process_block(hsiphash_context_t *ctx,uint64_t block)
{
    ctx->v[3]^=block;
    for(unsigned int i=0; i<ctx->c_rounds; i++)
    {
        hsiphash_round(ctx->v);
    }
    ctx->v[0]^=block;
}

static int hsiphash_starts_common(hsiphash_context_t *ctx,const uint8_t *key,unsigned int c_rounds,unsigned int d_rounds)
{
    if((ctx==NULL) || (key==NULL))
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    uint64_t k0=hsiphash_load64(key);
    uint64_t k1=hsiphash_load64(key+8);
    ctx->v[0]=k0^0x736F6D6570736575ULL;
    ctx->v[1]=k1^0x646F72616E646F6DULL;
    ctx->v[2]=k0^0x6C7967656E657261ULL;
    ctx->v[3]=k1^0x7465646279746573ULL;
    ctx->c_rounds=c_rounds;
    ctx->d_rounds=d_rounds;
    ctx->initialized=true;
    return 0;
}

static int hsiphash_update_common(hsiphash_context_t *ctx,const uint8_t *message,size_t message_len)
{
    if((ctx==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    if((message==NULL) && (message_len>0))
    {
        return -1;
    }
    if((uint64_t)message_len>(UINT64_MAX-ctx->total))
    {
        return -1;
    }
    ctx->total+=(uint64_t)message_len;
    while(message_len>0)
    {
        if(ctx->used>0)
        {
            size_t copy=HSIPHASH_BLOCK_SIZE-ctx->used;
            if(copy>message_len)
            {
                copy=message_len;
            }
            memcpy(&ctx->buffer[ctx->used],message,copy);
            ctx->used+=copy;
            message+=copy;
            message_len-=copy;
            if(ctx->used==HSIPHASH_BLOCK_SIZE)
            {
                hsiphash_process_block(ctx,hsiphash_load64(ctx->buffer));
                ctx->used=0;
            }
            continue;
        }
        if(message_len>=HSIPHASH_BLOCK_SIZE)
        {
            hsiphash_process_block(ctx,hsiphash_load64(message));
            message+=HSIPHASH_BLOCK_SIZE;
            message_len-=HSIPHASH_BLOCK_SIZE;
            continue;
        }
        memcpy(ctx->buffer,message,message_len);
        ctx->used=message_len;
        message_len=0;
    }
    return 0;
}

static int hsiphash_finish_common(hsiphash_context_t *ctx,hsiphash_tag_t tag)
{
    if((ctx==NULL) || (tag==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    uint64_t block=((uint64_t)(ctx->total&0xFF))<<56;
    for(size_t i=0; i<ctx->used; i++)
    {
        block|=((uint64_t)ctx->buffer[i])<<(8*i);
    }
    ctx->v[3]^=block;
    for(unsigned int i=0; i<ctx->c_rounds; i++)
    {
        hsiphash_round(ctx->v);
    }
    ctx->v[0]^=block;
    ctx->v[2]^=0xFF;
    for(unsigned int i=0; i<ctx->d_rounds; i++)
    {
        hsiphash_round(ctx->v);
    }
    uint64_t result=ctx->v[0]^ctx->v[1]^ctx->v[2]^ctx->v[3];
    hsiphash_store64(tag,result);
    hsecure_zero(ctx,sizeof(*ctx));
    return 0;
}

static int hsiphash_one_shot(const uint8_t *message,size_t message_len,const uint8_t *key,hsiphash_tag_t tag,unsigned int c_rounds,unsigned int d_rounds)
{
    if(tag==NULL)
    {
        return -1;
    }
    hsiphash_context_t ctx;
    int ret=hsiphash_starts_common(&ctx,key,c_rounds,d_rounds);
    if(ret==0)
    {
        ret=hsiphash_update_common(&ctx,message,message_len);
    }
    if(ret==0)
    {
        ret=hsiphash_finish_common(&ctx,tag);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

int hsiphash_starts(hsiphash_context_t *ctx,const uint8_t *key)
{
    return hsiphash_starts_common(ctx,key,2,4);
}

int hsiphash_update(hsiphash_context_t *ctx,const uint8_t *message,size_t message_len)
{
    return hsiphash_update_common(ctx,message,message_len);
}

int hsiphash_finish(hsiphash_context_t *ctx,hsiphash_tag_t tag)
{
    return hsiphash_finish_common(ctx,tag);
}

int hsiphash(const uint8_t *message,size_t message_len,const uint8_t *key,hsiphash_tag_t tag)
{
    return hsiphash_one_shot(message,message_len,key,tag,2,4);
}

int hsiphash13_starts(hsiphash_context_t *ctx,const uint8_t *key)
{
    return hsiphash_starts_common(ctx,key,1,3);
}

int hsiphash13_update(hsiphash_context_t *ctx,const uint8_t *message,size_t message_len)
{
    return hsiphash_update_common(ctx,message,message_len);
}

int hsiphash13_finish(hsiphash_context_t *ctx,hsiphash_tag_t tag)
{
    return hsiphash_finish_common(ctx,tag);
}

int hsiphash13(const uint8_t *message,size_t message_len,const uint8_t *key,hsiphash_tag_t tag)
{
    return hsiphash_one_shot(message,message_len,key,tag,1,3);
}
