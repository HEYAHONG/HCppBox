/***************************************************************
 * Name:      hnull.c
 * Purpose:   实现hnull接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* NULL密码：直接复制，兼容OpenSSL NULL cipher。 */
#include "hnull.h"
#include "string.h"

static int hnull_cipher(const uint8_t *in,uint8_t *out,size_t length)
{
    if(length==0)
    {
        return 0;
    }
    if((in==NULL) || (out==NULL))
    {
        return -1;
    }
    memmove(out,in,length);
    return 0;
}

int hnull_encrypt(const uint8_t *in,uint8_t *out,size_t length)
{
    return hnull_cipher(in,out,length);
}

int hnull_decrypt(const uint8_t *in,uint8_t *out,size_t length)
{
    return hnull_cipher(in,out,length);
}

int hnull_digest_starts(hnull_digest_context_t *ctx)
{
    if(ctx==NULL)
    {
        return -1;
    }
    ctx->total=0;
    return 0;
}

int hnull_digest_update(hnull_digest_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(ilen>0 && input==NULL)
    {
        return -1;
    }
    ctx->total+=(uint64_t)ilen;
    return 0;
}

int hnull_digest_finish(hnull_digest_context_t *ctx)
{
    if(ctx==NULL)
    {
        return -1;
    }
    return 0;
}

int hnull_digest(const uint8_t *input,size_t ilen)
{
    hnull_digest_context_t ctx;
    int ret=hnull_digest_starts(&ctx);
    if(ret==0)
    {
        ret=hnull_digest_update(&ctx,input,ilen);
    }
    if(ret==0)
    {
        ret=hnull_digest_finish(&ctx);
    }
    return ret;
}
