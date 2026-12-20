/***************************************************************
 * Name:      haes_eax.c
 * Purpose:   实现AES-EAX接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-14
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "haes.h"
#include "haead.h"
#include "hconstanttime.h"
#include "hsecurezero.h"
#include "string.h"

/*
 * AES-EAX: CTR + OMAC(0/1/2)
 */

static bool haes_eax_encrypt_block(const void *ctx,const uint8_t in[HAES_BLOCK_SIZE],uint8_t out[HAES_BLOCK_SIZE])
{
    haes_encrypt(in,out,(const haes_key_t *)ctx);
    return true;
}

static void haes_eax_omac(const haes_eax_context_t *ctx,uint8_t tag,const uint8_t *data,size_t length,uint8_t mac[HAES_BLOCK_SIZE])
{
    uint8_t prefix[HAES_BLOCK_SIZE]= {0};
    prefix[HAES_BLOCK_SIZE-1]=tag;

    haead_cmac_context_t cmac;
    haead_cmac_init(&cmac,haes_eax_encrypt_block,&ctx->key);
    haead_cmac_update(&cmac,prefix,sizeof(prefix));
    haead_cmac_update(&cmac,data,length);
    haead_cmac_final(&cmac,mac);

    hsecure_zero(prefix,sizeof(prefix));
    hsecure_zero(&cmac,sizeof(cmac));
}

static bool haes_eax_check_parameters(const haes_eax_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *out)
{
    if((ctx==NULL) || ((ctx->bits!=128) && (ctx->bits!=192) && (ctx->bits!=256)))
    {
        return false;
    }
    if((nonce==NULL) && (nonce_length>0))
    {
        return false;
    }
    if((aad==NULL) && (aad_length>0))
    {
        return false;
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        return false;
    }
    return true;
}

int haes_eax_set_key(haes_eax_context_t *ctx,const uint8_t *userKey,const int bits)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if((userKey==NULL) || ((bits!=128) && (bits!=192) && (bits!=256)))
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    if(haes_set_encrypt_key(userKey,bits,&ctx->key)!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    ctx->bits=bits;
    return 0;
}

bool haes_eax_encrypt(const haes_eax_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAES_EAX_TAG_SIZE])
{
    if((tag==NULL) || !haes_eax_check_parameters(ctx,nonce,nonce_length,aad,aad_length,in,length,out))
    {
        if(tag!=NULL)
        {
            hsecure_zero(tag,HAES_EAX_TAG_SIZE);
        }
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }

    uint8_t nonce_mac[HAES_BLOCK_SIZE];
    uint8_t aad_mac[HAES_BLOCK_SIZE];
    uint8_t message_mac[HAES_BLOCK_SIZE];
    uint8_t counter[HAES_BLOCK_SIZE];
    haes_eax_omac(ctx,0,nonce,nonce_length,nonce_mac);
    haes_eax_omac(ctx,1,aad,aad_length,aad_mac);
    memcpy(counter,nonce_mac,sizeof(counter));
    if((length>0) && (haes_ctr_crypt_ex(in,out,length,&ctx->key,counter)!=0))
    {
        if(out!=NULL)
        {
            memset(out,0,length);
        }
        hsecure_zero(nonce_mac,sizeof(nonce_mac));
        hsecure_zero(aad_mac,sizeof(aad_mac));
        hsecure_zero(counter,sizeof(counter));
        return false;
    }
    haes_eax_omac(ctx,2,out,length,message_mac);
    for(size_t i=0; i<HAES_EAX_TAG_SIZE; i++)
    {
        tag[i]=(uint8_t)(nonce_mac[i]^aad_mac[i]^message_mac[i]);
    }

    hsecure_zero(nonce_mac,sizeof(nonce_mac));
    hsecure_zero(aad_mac,sizeof(aad_mac));
    hsecure_zero(message_mac,sizeof(message_mac));
    hsecure_zero(counter,sizeof(counter));
    return true;
}

bool haes_eax_decrypt(const haes_eax_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HAES_EAX_TAG_SIZE],uint8_t *out)
{
    if((tag==NULL) || !haes_eax_check_parameters(ctx,nonce,nonce_length,aad,aad_length,in,length,out))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }

    uint8_t nonce_mac[HAES_BLOCK_SIZE];
    uint8_t aad_mac[HAES_BLOCK_SIZE];
    uint8_t message_mac[HAES_BLOCK_SIZE];
    uint8_t expected[HAES_EAX_TAG_SIZE];
    uint8_t counter[HAES_BLOCK_SIZE];
    haes_eax_omac(ctx,0,nonce,nonce_length,nonce_mac);
    haes_eax_omac(ctx,1,aad,aad_length,aad_mac);
    haes_eax_omac(ctx,2,in,length,message_mac);
    for(size_t i=0; i<HAES_EAX_TAG_SIZE; i++)
    {
        expected[i]=(uint8_t)(nonce_mac[i]^aad_mac[i]^message_mac[i]);
    }
    if(length>0)
    {
        memcpy(counter,nonce_mac,sizeof(counter));
        if(haes_ctr_crypt_ex(in,out,length,&ctx->key,counter)!=0)
        {
            if((out!=NULL) && (length>0))
            {
                memset(out,0,length);
            }
            hsecure_zero(nonce_mac,sizeof(nonce_mac));
            hsecure_zero(aad_mac,sizeof(aad_mac));
            hsecure_zero(message_mac,sizeof(message_mac));
            hsecure_zero(expected,sizeof(expected));
            hsecure_zero(counter,sizeof(counter));
            return false;
        }
    }
    bool ok=(hconstant_time_memcmp(expected,tag,sizeof(expected))==0);
    if(!ok && (length>0))
    {
        memset(out,0,length);
    }

    hsecure_zero(nonce_mac,sizeof(nonce_mac));
    hsecure_zero(aad_mac,sizeof(aad_mac));
    hsecure_zero(message_mac,sizeof(message_mac));
    hsecure_zero(expected,sizeof(expected));
    hsecure_zero(counter,sizeof(counter));
    return ok;
}
