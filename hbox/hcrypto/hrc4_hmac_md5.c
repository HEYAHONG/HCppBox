/***************************************************************
 * Name:      hrc4_hmac_md5.c
 * Purpose:   实现hrc4_hmac_md5接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* OpenSSL RC4-HMAC-MD5拼接模式：RC4流加密与TLS HMAC-MD5。 */
#include "hrc4_hmac_md5.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include "../hdefaults.h"
#include "string.h"

static bool hrc4_hmac_md5_tls_length(const uint8_t aad[HRC4_HMAC_MD5_TLS_AAD_SIZE],size_t *length)
{
    if((aad==NULL) || (length==NULL))
    {
        return false;
    }
    *length=((size_t)aad[HRC4_HMAC_MD5_TLS_AAD_SIZE-2]<<8)|(size_t)aad[HRC4_HMAC_MD5_TLS_AAD_SIZE-1];
    return true;
}

static int hrc4_hmac_md5_compute(const hrc4_hmac_md5_context_t *ctx,const uint8_t aad[HRC4_HMAC_MD5_TLS_AAD_SIZE],const uint8_t *data,size_t length,uint8_t digest[HRC4_HMAC_MD5_DIGEST_SIZE])
{
    hhmac_md5_context_t hmac=ctx->hmac;
    if(hhmac_md5_update(&hmac,aad,HRC4_HMAC_MD5_TLS_AAD_SIZE)!=0)
    {
        hsecure_zero(&hmac,sizeof(hmac));
        return -1;
    }
    if((length>0) && (hhmac_md5_update(&hmac,data,length)!=0))
    {
        hsecure_zero(&hmac,sizeof(hmac));
        return -1;
    }
    if(hhmac_md5_finish(&hmac)!=0)
    {
        hsecure_zero(&hmac,sizeof(hmac));
        return -1;
    }
    memcpy(digest,hmac.hash_result,sizeof(hmac.hash_result));
    hsecure_zero(&hmac,sizeof(hmac));
    return 0;
}

int hrc4_hmac_md5_set_key(hrc4_hmac_md5_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *mac_key,size_t mac_key_length)
{
    if((ctx==NULL) || (key==NULL) || (key_length==0))
    {
        return -1;
    }
    if((mac_key==NULL) && (mac_key_length>0))
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    hrc4_set_key(&ctx->rc4,key,key_length);
    if(hhmac_md5_starts(&ctx->hmac,mac_key,mac_key_length)!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    ctx->initialized=true;
    return 0;
}

int hrc4_hmac_md5_set_tls_aad(hrc4_hmac_md5_context_t *ctx,const uint8_t aad[HRC4_HMAC_MD5_TLS_AAD_SIZE])
{
    if((ctx==NULL) || (aad==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    memcpy(ctx->aad,aad,sizeof(ctx->aad));
    ctx->tls=true;
    return 0;
}

static int hrc4_hmac_md5_encrypt_core(const hrc4_hmac_md5_context_t *ctx,hrc4_context_t *rc4,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if((ctx==NULL) || (!ctx->initialized) || (rc4==NULL) || (out==NULL) || (out_length==NULL))
    {
        return -1;
    }
    if((in_length>0) && (in==NULL))
    {
        return -1;
    }
    if(ctx->tls)
    {
        size_t payload_length=0;
        if(!hrc4_hmac_md5_tls_length(ctx->aad,&payload_length))
        {
            return -1;
        }
        if(in_length!=payload_length)
        {
            return -1;
        }
        if(in_length>(SIZE_MAX-HRC4_HMAC_MD5_DIGEST_SIZE))
        {
            return -1;
        }
        size_t total_length=in_length+HRC4_HMAC_MD5_DIGEST_SIZE;
        if(out_size<total_length)
        {
            return -1;
        }
        uint8_t digest[HRC4_HMAC_MD5_DIGEST_SIZE];
        if(hrc4_hmac_md5_compute(ctx,ctx->aad,in,in_length,digest)!=0)
        {
            return -1;
        }
        memmove(out,in,in_length);
        memcpy(out+in_length,digest,sizeof(digest));
        hsecure_zero(digest,sizeof(digest));
        hrc4_rc4(rc4,total_length,out,out);
        *out_length=total_length;
        return 0;
    }
    if(out_size<in_length)
    {
        return -1;
    }
    hrc4_rc4(rc4,in_length,in,out);
    *out_length=in_length;
    return 0;
}

static int hrc4_hmac_md5_decrypt_core(const hrc4_hmac_md5_context_t *ctx,hrc4_context_t *rc4,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if((ctx==NULL) || (!ctx->initialized) || (rc4==NULL) || (in==NULL) || (out==NULL) || (out_length==NULL))
    {
        return -1;
    }
    if(ctx->tls)
    {
        size_t total_length=0;
        if(!hrc4_hmac_md5_tls_length(ctx->aad,&total_length))
        {
            return -1;
        }
        if(total_length<HRC4_HMAC_MD5_DIGEST_SIZE)
        {
            return -1;
        }
        if(in_length!=total_length)
        {
            return -1;
        }
        size_t payload_length=in_length-HRC4_HMAC_MD5_DIGEST_SIZE;
        if(out_size<payload_length)
        {
            return -1;
        }
        uint8_t *buffer=(uint8_t *)hmalloc(in_length);
        if(buffer==NULL)
        {
            return -1;
        }
        hrc4_rc4(rc4,in_length,in,buffer);
        uint8_t digest[HRC4_HMAC_MD5_DIGEST_SIZE];
        uint8_t aad[HRC4_HMAC_MD5_TLS_AAD_SIZE];
        memcpy(aad,ctx->aad,sizeof(aad));
        aad[HRC4_HMAC_MD5_TLS_AAD_SIZE-2]=(uint8_t)(payload_length>>8);
        aad[HRC4_HMAC_MD5_TLS_AAD_SIZE-1]=(uint8_t)payload_length;
        int check=-1;
        if(hrc4_hmac_md5_compute(ctx,aad,buffer,payload_length,digest)==0)
        {
            check=hconstant_time_memcmp(digest,buffer+payload_length,sizeof(digest));
        }
        hsecure_zero(aad,sizeof(aad));
        hsecure_zero(digest,sizeof(digest));
        if(check!=0)
        {
            hsecure_zero(buffer,in_length);
            hfree(buffer);
            hsecure_zero(out,payload_length);
            return -1;
        }
        memcpy(out,buffer,payload_length);
        hsecure_zero(buffer,in_length);
        hfree(buffer);
        *out_length=payload_length;
        return 0;
    }
    if(out_size<in_length)
    {
        return -1;
    }
    hrc4_rc4(rc4,in_length,in,out);
    *out_length=in_length;
    return 0;
}

int hrc4_hmac_md5_encrypt(const hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    hrc4_context_t rc4=ctx->rc4;
    int ret=hrc4_hmac_md5_encrypt_core(ctx,&rc4,in,in_length,out,out_size,out_length);
    hsecure_zero(&rc4,sizeof(rc4));
    return ret;
}

int hrc4_hmac_md5_decrypt(const hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    hrc4_context_t rc4=ctx->rc4;
    int ret=hrc4_hmac_md5_decrypt_core(ctx,&rc4,in,in_length,out,out_size,out_length);
    hsecure_zero(&rc4,sizeof(rc4));
    return ret;
}

int hrc4_hmac_md5_encrypt_update(hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    hrc4_context_t rc4=ctx->rc4;
    int ret=hrc4_hmac_md5_encrypt_core(ctx,&rc4,in,in_length,out,out_size,out_length);
    if(ret==0)
    {
        ctx->rc4=rc4;
    }
    hsecure_zero(&rc4,sizeof(rc4));
    return ret;
}

int hrc4_hmac_md5_decrypt_update(hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if(ctx==NULL)
    {
        return -1;
    }
    hrc4_context_t rc4=ctx->rc4;
    int ret=hrc4_hmac_md5_decrypt_core(ctx,&rc4,in,in_length,out,out_size,out_length);
    if(ret==0)
    {
        ctx->rc4=rc4;
    }
    hsecure_zero(&rc4,sizeof(rc4));
    return ret;
}

int hrc4_hmac_md5_advance(hrc4_hmac_md5_context_t *ctx,size_t length)
{
    uint8_t zeros[64];
    if((ctx==NULL) || (!ctx->initialized))
    {
        return -1;
    }
    memset(zeros,0,sizeof(zeros));
    while(length>0)
    {
        size_t chunk=(length<sizeof(zeros))?length:sizeof(zeros);
        hrc4_rc4(&ctx->rc4,chunk,zeros,zeros);
        length-=chunk;
    }
    hsecure_zero(zeros,sizeof(zeros));
    return 0;
}
