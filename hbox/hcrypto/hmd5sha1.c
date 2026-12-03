/***************************************************************
 * Name:      hmd5sha1.c
 * Purpose:   实现MD5-SHA1接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hmd5sha1.h"

int hmd5sha1_starts(hmd5sha1_context_t *ctx)
{
    if(ctx==NULL)
    {
        return -1;
    }
    int ret=hmd5_starts(&ctx->md5);
    if(ret==0)
    {
        ret=hsha1_starts(&ctx->sha1);
    }
    return ret;
}

int hmd5sha1_update(hmd5sha1_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    int ret=hmd5_update(&ctx->md5,input,ilen);
    if(ret==0)
    {
        ret=hsha1_update(&ctx->sha1,input,ilen);
    }
    return ret;
}

int hmd5sha1_finish(hmd5sha1_context_t *ctx,hmd5sha1_t output)
{
    if((ctx==NULL)||(output==NULL))
    {
        return -1;
    }
    int ret=hmd5_finish(&ctx->md5,output);
    if(ret==0)
    {
        ret=hsha1_finish(&ctx->sha1,&output[16]);
    }
    return ret;
}

int hmd5sha1(const uint8_t *input,size_t ilen,hmd5sha1_t output)
{
    hmd5sha1_context_t ctx;
    int ret=hmd5sha1_starts(&ctx);
    if(ret==0) ret=hmd5sha1_update(&ctx,input,ilen);
    if(ret==0) ret=hmd5sha1_finish(&ctx,output);
    return ret;
}
