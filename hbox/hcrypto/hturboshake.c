/***************************************************************
 * Name:      hturboshake.c
 * Purpose:   实现hturboshake接口（RFC 9861）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hturboshake.h"

static int hturboshake_starts(hturboshake_context_t *ctx,size_t rate,unsigned int domain)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(domain<1 || domain>0x7F)
    {
        return -1;
    }
    return hkeccak_sponge_init(&ctx->sponge,rate,(uint8_t)domain,12);
}

static int hturboshake_update(hturboshake_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hkeccak_sponge_absorb((ctx==NULL)?NULL:&ctx->sponge,input,ilen);
}

static int hturboshake_finish(hturboshake_context_t *ctx,uint8_t *output,size_t olen)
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

static int hturboshake_one_shot(size_t rate,const uint8_t *input,size_t ilen,unsigned int domain,uint8_t *output,size_t olen)
{
    if(olen>0 && output==NULL)
    {
        return -1;
    }
    hturboshake_context_t ctx;
    int ret=hturboshake_starts(&ctx,rate,domain);
    if(ret==0)
    {
        ret=hturboshake_update(&ctx,input,ilen);
    }
    if(ret==0)
    {
        ret=hturboshake_finish(&ctx,output,olen);
    }
    return ret;
}

int hturboshake128_starts(hturboshake_context_t *ctx,unsigned int domain)
{
    return hturboshake_starts(ctx,HTURBOSHAKE128_BLOCK_SIZE,domain);
}

int hturboshake128_update(hturboshake_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hturboshake_update(ctx,input,ilen);
}

int hturboshake128_finish(hturboshake_context_t *ctx,uint8_t *output,size_t olen)
{
    return hturboshake_finish(ctx,output,olen);
}

int hturboshake128(const uint8_t *input,size_t ilen,unsigned int domain,uint8_t *output,size_t olen)
{
    return hturboshake_one_shot(HTURBOSHAKE128_BLOCK_SIZE,input,ilen,domain,output,olen);
}

int hturboshake256_starts(hturboshake_context_t *ctx,unsigned int domain)
{
    return hturboshake_starts(ctx,HTURBOSHAKE256_BLOCK_SIZE,domain);
}

int hturboshake256_update(hturboshake_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return hturboshake_update(ctx,input,ilen);
}

int hturboshake256_finish(hturboshake_context_t *ctx,uint8_t *output,size_t olen)
{
    return hturboshake_finish(ctx,output,olen);
}

int hturboshake256(const uint8_t *input,size_t ilen,unsigned int domain,uint8_t *output,size_t olen)
{
    return hturboshake_one_shot(HTURBOSHAKE256_BLOCK_SIZE,input,ilen,domain,output,olen);
}
