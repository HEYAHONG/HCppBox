/***************************************************************
 * Name:      hmdc2.c
 * Purpose:   实现hmdc2接口（ISO 10118-2，OpenSSL legacy语义）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hmdc2.h"
#include "hdes.h"

static void hmdc2_body(hmdc2_context_t *ctx,const uint8_t *input,size_t length)
{
    for(size_t offset=0; offset<length; offset+=8)
    {
        uint8_t d[8];
        uint8_t dd[8];
        uint8_t key[8];
        hdes_key_t des;

        memcpy(d,input+offset,sizeof(d));
        memcpy(dd,d,sizeof(dd));

        ctx->h[0]=(uint8_t)((ctx->h[0]&0x9F)|0x40);
        ctx->hh[0]=(uint8_t)((ctx->hh[0]&0x9F)|0x20);

        memcpy(key,ctx->h,sizeof(key));
        if(hdes_set_key(key,&des)==0)
        {
            hdes_encrypt_block(&des,d,d);
        }

        memcpy(key,ctx->hh,sizeof(key));
        if(hdes_set_key(key,&des)==0)
        {
            hdes_encrypt_block(&des,dd,dd);
        }

        for(size_t i=0; i<4; i++)
        {
            uint8_t tin=input[offset+i]^d[i];
            uint8_t ttin=input[offset+i]^dd[i];
            ctx->h[i]=tin;
            ctx->hh[i]=ttin;
        }
        for(size_t i=4; i<8; i++)
        {
            uint8_t tin=input[offset+i]^d[i];
            uint8_t ttin=input[offset+i]^dd[i];
            ctx->h[i]=ttin;
            ctx->hh[i]=tin;
        }
    }
}

int hmdc2_starts(hmdc2_context_t *ctx)
{
    return hmdc2_starts_ex(ctx,1);
}

int hmdc2_starts_ex(hmdc2_context_t *ctx,unsigned int pad_type)
{
    if(ctx==NULL)
    {
        return -1;
    }
    memset(ctx,0,sizeof(hmdc2_context_t));
    memset(ctx->h,0x52,sizeof(ctx->h));
    memset(ctx->hh,0x25,sizeof(ctx->hh));
    ctx->pad_type=pad_type;
    return 0;
}

int hmdc2_update(hmdc2_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL)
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
        size_t left=sizeof(ctx->buffer)-ctx->index;
        size_t copy=(ilen<left)?ilen:left;
        memcpy(ctx->buffer+ctx->index,input,copy);
        ctx->index+=copy;
        input+=copy;
        ilen-=copy;
        if(ctx->index==sizeof(ctx->buffer))
        {
            hmdc2_body(ctx,ctx->buffer,sizeof(ctx->buffer));
            ctx->index=0;
        }
    }
    return 0;
}

int hmdc2_finish(hmdc2_context_t *ctx,hmdc2_mdc2_t output)
{
    if(ctx==NULL || output==NULL)
    {
        return -1;
    }
    size_t used=ctx->index;
    if(used>0 || ctx->pad_type==2)
    {
        if(ctx->pad_type==2)
        {
            ctx->buffer[used++]=0x80;
        }
        memset(ctx->buffer+used,0,sizeof(ctx->buffer)-used);
        hmdc2_body(ctx,ctx->buffer,sizeof(ctx->buffer));
    }
    memcpy(output,ctx->h,sizeof(ctx->h));
    memcpy(output+sizeof(ctx->h),ctx->hh,sizeof(ctx->hh));
    return 0;
}

int hmdc2_mdc2(const uint8_t *input,size_t ilen,hmdc2_mdc2_t output)
{
    if(output==NULL)
    {
        return -1;
    }
    hmdc2_context_t ctx;
    int ret=hmdc2_starts(&ctx);
    if(ret==0)
    {
        ret=hmdc2_update(&ctx,input,ilen);
    }
    if(ret==0)
    {
        ret=hmdc2_finish(&ctx,output);
    }
    return ret;
}
