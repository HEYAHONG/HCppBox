/***************************************************************
 * Name:      hdes3_wrap.c
 * Purpose:   实现hdes3_wrap接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* RFC 3217 3DES密钥封装：DES-EDE3-CBC、随机IV与SHA-1完整性校验。 */
#include "hdes3_wrap.h"
#include "hsha.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include "../hdefaults.h"
#include "string.h"

#define HDES3_WRAP_MAX_LENGTH   (SIZE_MAX-HDES3_WRAP_OVERHEAD)

static const uint8_t hdes3_wrap_fixed_iv[HDES3_WRAP_IV_SIZE]=
{
    0x4a,0xdd,0xa2,0x2c,0x79,0xe8,0x21,0x05
};

static void hdes3_wrap_reverse(uint8_t *buffer,size_t length)
{
    for(size_t i=0; i<(length/2); i++)
    {
        uint8_t tmp=buffer[i];
        buffer[i]=buffer[length-1-i];
        buffer[length-1-i]=tmp;
    }
}

static int hdes3_wrap_sha1(const uint8_t *data,size_t length,uint8_t output[20])
{
    hsha1_context_t ctx;
    if(hsha1_starts(&ctx)!=0)
    {
        return -1;
    }
    if((length>0) && (hsha1_update(&ctx,data,length)!=0))
    {
        return -1;
    }
    return hsha1_finish(&ctx,output);
}

int hdes3_wrap_set_key(hdes3_wrap_context_t *ctx,const uint8_t key[HDES3_KEY_SIZE])
{
    if((ctx==NULL) || (key==NULL))
    {
        return -1;
    }
    return hdes3_set_key_ede(key,&ctx->key);
}

static int hdes3_wrap_encrypt_internal(const hdes3_wrap_context_t *ctx,const uint8_t iv[HDES3_WRAP_IV_SIZE],const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if((ctx==NULL) || (iv==NULL) || (out==NULL) || (out_length==NULL))
    {
        return -1;
    }
    if((in_length==0) || (in_length>HDES3_WRAP_MAX_LENGTH) || ((in_length%HDES_BLOCK_SIZE)!=0))
    {
        return -1;
    }
    if((in_length>0) && (in==NULL))
    {
        return -1;
    }
    size_t total_length=in_length+HDES3_WRAP_OVERHEAD;
    if(out_size<total_length)
    {
        return -1;
    }
    uint8_t *buffer=(uint8_t *)hmalloc(total_length);
    if(buffer==NULL)
    {
        return -1;
    }
    int result=-1;
    uint8_t sha1[20];
    do
    {
        if(hdes3_wrap_sha1(in,in_length,sha1)!=0)
        {
            break;
        }
        if(in_length>0)
        {
            memcpy(buffer,in,in_length);
        }
        memcpy(buffer+in_length,sha1,HDES3_WRAP_IV_SIZE);
        hsecure_zero(sha1,sizeof(sha1));
        if(hdes3_cbc_encrypt_ex(&ctx->key,iv,buffer,buffer,in_length+HDES3_WRAP_IV_SIZE,true)!=0)
        {
            break;
        }
        memcpy(out,iv,HDES3_WRAP_IV_SIZE);
        memcpy(out+HDES3_WRAP_IV_SIZE,buffer,total_length-HDES3_WRAP_IV_SIZE);
        hdes3_wrap_reverse(out,total_length);
        if(hdes3_cbc_encrypt_ex(&ctx->key,hdes3_wrap_fixed_iv,out,out,total_length,true)!=0)
        {
            break;
        }
        *out_length=total_length;
        result=0;
    }
    while(0);
    hsecure_zero(buffer,total_length);
    hfree(buffer);
    return result;
}

int hdes3_wrap_encrypt(const hdes3_wrap_context_t *ctx,const uint8_t iv[HDES3_WRAP_IV_SIZE],const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    return hdes3_wrap_encrypt_internal(ctx,iv,in,in_length,out,out_size,out_length);
}

int hdes3_wrap_encrypt_rand(const hdes3_wrap_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    uint8_t iv[HDES3_WRAP_IV_SIZE];
    if(hgetrandom(iv,sizeof(iv),0)!=(hgetrandom_ssize_t)sizeof(iv))
    {
        hsecure_zero(iv,sizeof(iv));
        return -1;
    }
    int result=hdes3_wrap_encrypt_internal(ctx,iv,in,in_length,out,out_size,out_length);
    hsecure_zero(iv,sizeof(iv));
    return result;
}

int hdes3_wrap_decrypt(const hdes3_wrap_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length)
{
    if((ctx==NULL) || (in==NULL) || (out==NULL) || (out_length==NULL))
    {
        return -1;
    }
    if((in_length<HDES3_WRAP_OVERHEAD+HDES_BLOCK_SIZE) || ((in_length%HDES_BLOCK_SIZE)!=0))
    {
        return -1;
    }
    size_t plain_length=in_length-HDES3_WRAP_OVERHEAD;
    if(out_size<plain_length)
    {
        return -1;
    }
    uint8_t *buffer=(uint8_t *)hmalloc(in_length);
    uint8_t *plain=(uint8_t *)hmalloc(in_length);
    if((buffer==NULL) || (plain==NULL))
    {
        if(buffer!=NULL)
        {
            hfree(buffer);
        }
        if(plain!=NULL)
        {
            hfree(plain);
        }
        return -1;
    }
    int result=-1;
    uint8_t sha1[20];
    do
    {
        if(hdes3_cbc_encrypt_ex(&ctx->key,hdes3_wrap_fixed_iv,in,buffer,in_length,false)!=0)
        {
            break;
        }
        hdes3_wrap_reverse(buffer,in_length);
        if(hdes3_cbc_encrypt_ex(&ctx->key,buffer,buffer+HDES3_WRAP_IV_SIZE,plain,in_length-HDES3_WRAP_IV_SIZE,false)!=0)
        {
            break;
        }
        if(hdes3_wrap_sha1(plain,plain_length,sha1)!=0)
        {
            break;
        }
        int check=hconstant_time_memcmp(sha1,plain+plain_length,HDES3_WRAP_IV_SIZE);
        hsecure_zero(sha1,sizeof(sha1));
        if(check!=0)
        {
            break;
        }
        memcpy(out,plain,plain_length);
        *out_length=plain_length;
        result=0;
    }
    while(0);
    hsecure_zero(buffer,in_length);
    hsecure_zero(plain,in_length);
    hfree(buffer);
    hfree(plain);
    return result;
}
