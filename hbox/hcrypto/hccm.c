/***************************************************************
 * Name:      hccm.c
 * Purpose:   实现hccm接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hccm.h"
#include "haead.h"
#include "hsecurezero.h"

static bool hccm_encrypt_block(const void *ctx,const uint8_t in[HAES_BLOCK_SIZE],uint8_t out[HAES_BLOCK_SIZE])
{
    haes_encrypt(in,out,(const haes_key_t *)ctx);
    return true;
}

int hccm_set_key(hccm_context_t *ctx,const uint8_t *userKey,const int bits,const size_t tag_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(userKey==NULL)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    if((tag_length < HCCM_TAG_SIZE_MIN) || (tag_length > HCCM_TAG_SIZE_MAX) || ((tag_length%2)!=0))
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    if((bits!=128) && (bits!=192) && (bits!=256))
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    if(haes_set_encrypt_key(userKey,bits,&ctx->key)!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    ctx->tag_length=tag_length;
    ctx->bits=bits;
    return 0;
}

static bool hccm_context_valid(const hccm_context_t *ctx)
{
    return (ctx!=NULL) && ((ctx->bits==128) || (ctx->bits==192) || (ctx->bits==256))
           && (ctx->tag_length>=HCCM_TAG_SIZE_MIN) && (ctx->tag_length<=HCCM_TAG_SIZE_MAX)
           && ((ctx->tag_length%2)==0);
}

bool hccm_encrypt(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag)
{
    if(!hccm_context_valid(ctx))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        if((tag!=NULL) && (ctx!=NULL) && (ctx->tag_length>=HCCM_TAG_SIZE_MIN) && (ctx->tag_length<=HCCM_TAG_SIZE_MAX))
        {
            hsecure_zero(tag,ctx->tag_length);
        }
        return false;
    }
    bool ok=haead_ccm_encrypt(hccm_encrypt_block,&ctx->key,ctx->tag_length,nonce,nonce_length,aad,aad_length,in,length,out,tag);
    if(!ok)
    {
        if(tag!=NULL)
        {
            hsecure_zero(tag,ctx->tag_length);
        }
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
    }
    return ok;
}

bool hccm_decrypt(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out)
{
    if(!hccm_context_valid(ctx))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    bool ok=haead_ccm_decrypt(hccm_encrypt_block,&ctx->key,ctx->tag_length,nonce,nonce_length,aad,aad_length,in,length,tag,out);
    if(!ok && (out!=NULL) && (length>0))
    {
        memset(out,0,length);
    }
    return ok;
}
