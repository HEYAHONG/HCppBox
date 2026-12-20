/***************************************************************
 * Name:      haes_gcm_siv.c
 * Purpose:   实现AES-GCM-SIV接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "haes.h"
#include "haead.h"
#include "hconstanttime.h"
#include "hsecurezero.h"

/*
 * AES-GCM-SIV（RFC 8452）
 */

static void haes_gcm_siv_put_le32(uint8_t *out,uint32_t value)
{
    for(size_t i=0; i<4; i++)
    {
        out[i]=(uint8_t)(value>>(i*8));
    }
}

static void haes_gcm_siv_put_le64(uint8_t *out,uint64_t value)
{
    for(size_t i=0; i<8; i++)
    {
        out[i]=(uint8_t)(value>>(i*8));
    }
}

static void haes_gcm_siv_derive_key(const haes_gcm_siv_context_t *ctx,const uint8_t nonce[HAES_GCM_SIV_NONCE_SIZE],uint8_t auth_key[HAES_BLOCK_SIZE],uint8_t *enc_key)
{
    uint8_t block[HAES_BLOCK_SIZE];
    uint8_t out[HAES_BLOCK_SIZE];
    uint32_t counter=0;
    size_t key_length=(size_t)ctx->bits/8;
    for(size_t i=0; i<2; i++)
    {
        memset(block,0,sizeof(block));
        haes_gcm_siv_put_le32(block,counter);
        memcpy(block+4,nonce,HAES_GCM_SIV_NONCE_SIZE);
        haes_encrypt(block,out,&ctx->key);
        memcpy(auth_key+i*8,out,8);
        counter++;
    }
    for(size_t i=0; i<key_length; i+=8)
    {
        memset(block,0,sizeof(block));
        haes_gcm_siv_put_le32(block,counter);
        memcpy(block+4,nonce,HAES_GCM_SIV_NONCE_SIZE);
        haes_encrypt(block,out,&ctx->key);
        memcpy(enc_key+i,out,8);
        counter++;
    }
    hsecure_zero(block,sizeof(block));
    hsecure_zero(out,sizeof(out));
}

static bool haes_gcm_siv_context_valid(const haes_gcm_siv_context_t *ctx)
{
    return (ctx!=NULL) && ((ctx->bits==128) || (ctx->bits==192) || (ctx->bits==256));
}

static bool haes_gcm_siv_ctr32(const haes_gcm_siv_context_t *ctx,const uint8_t *enc_key,const uint8_t init_counter[HAES_BLOCK_SIZE],const uint8_t *in,uint8_t *out,size_t length)
{
    uint8_t key_ctx[32]= {0};
    memcpy(key_ctx,enc_key,(size_t)ctx->bits/8);
    haes_key_t key;
    memset(&key,0,sizeof(key));
    int result=haes_set_encrypt_key(key_ctx,ctx->bits,&key);
    hsecure_zero(key_ctx,sizeof(key_ctx));
    if(result!=0)
    {
        hsecure_zero(&key,sizeof(key));
        return false;
    }

    uint8_t counter[HAES_BLOCK_SIZE];
    memcpy(counter,init_counter,HAES_BLOCK_SIZE);
    uint8_t keystream[HAES_BLOCK_SIZE]= {0};
    size_t offset=0;
    while(offset<length)
    {
        haes_encrypt(counter,keystream,&key);
        uint32_t value=0;
        for(size_t i=0; i<4; i++)
        {
            value|=(uint32_t)counter[i]<<(i*8);
        }
        value++;
        haes_gcm_siv_put_le32(counter,value);
        size_t block_length=length-offset;
        if(block_length>HAES_BLOCK_SIZE)
        {
            block_length=HAES_BLOCK_SIZE;
        }
        for(size_t i=0; i<block_length; i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^keystream[i]);
        }
        offset+=block_length;
    }
    hsecure_zero(&key,sizeof(key));
    hsecure_zero(counter,sizeof(counter));
    hsecure_zero(keystream,sizeof(keystream));
    return true;
}

static bool haes_gcm_siv_tag(const haes_gcm_siv_context_t *ctx,const uint8_t nonce[HAES_GCM_SIV_NONCE_SIZE],const uint8_t auth_key[HAES_BLOCK_SIZE],const uint8_t *enc_key,const uint8_t *aad,size_t aad_length,const uint8_t *text,size_t length,uint8_t tag[HAES_GCM_SIV_TAG_SIZE])
{
    uint8_t h[HAES_BLOCK_SIZE];
    haead_polyval_init(h,auth_key);
    uint8_t s[HAES_BLOCK_SIZE]= {0};
    haead_polyval_update(s,h,aad,aad_length);
    haead_polyval_update(s,h,text,length);
    uint8_t lengths[HAES_BLOCK_SIZE];
    haes_gcm_siv_put_le64(lengths,(uint64_t)aad_length*8);
    haes_gcm_siv_put_le64(lengths+8,(uint64_t)length*8);
    haead_polyval_update(s,h,lengths,sizeof(lengths));
    for(size_t i=0; i<HAES_GCM_SIV_NONCE_SIZE; i++)
    {
        s[i]^=nonce[i];
    }
    s[HAES_BLOCK_SIZE-1]&=0x7f;

    uint8_t key_ctx[32]= {0};
    memcpy(key_ctx,enc_key,(size_t)ctx->bits/8);
    haes_key_t key;
    memset(&key,0,sizeof(key));
    int result=haes_set_encrypt_key(key_ctx,ctx->bits,&key);
    hsecure_zero(key_ctx,sizeof(key_ctx));
    if(result!=0)
    {
        hsecure_zero(&key,sizeof(key));
        hsecure_zero(h,sizeof(h));
        hsecure_zero(s,sizeof(s));
        hsecure_zero(lengths,sizeof(lengths));
        hsecure_zero(tag,HAES_GCM_SIV_TAG_SIZE);
        return false;
    }
    haes_encrypt(s,tag,&key);
    hsecure_zero(&key,sizeof(key));
    hsecure_zero(h,sizeof(h));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(lengths,sizeof(lengths));
    return true;
}

int haes_gcm_siv_set_key(haes_gcm_siv_context_t *ctx,const uint8_t *userKey,const int bits)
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
    int result=haes_set_encrypt_key(userKey,bits,&ctx->key);
    if(result!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return result;
    }
    ctx->bits=bits;
    return 0;
}

bool haes_gcm_siv_encrypt(const haes_gcm_siv_context_t *ctx,const uint8_t nonce[HAES_GCM_SIV_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAES_GCM_SIV_TAG_SIZE])
{
    if((tag!=NULL) && ((ctx==NULL) || (nonce==NULL) || (!haes_gcm_siv_context_valid(ctx))))
    {
        hsecure_zero(tag,HAES_GCM_SIV_TAG_SIZE);
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    if((ctx==NULL) || (nonce==NULL) || (tag==NULL))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    if((aad_length>0) && (aad==NULL))
    {
        hsecure_zero(tag,HAES_GCM_SIV_TAG_SIZE);
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        hsecure_zero(tag,HAES_GCM_SIV_TAG_SIZE);
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }

    uint8_t auth_key[HAES_BLOCK_SIZE];
    uint8_t enc_key[32]= {0};
    haes_gcm_siv_derive_key(ctx,nonce,auth_key,enc_key);
    uint8_t counter[HAES_BLOCK_SIZE];
    bool ok=haes_gcm_siv_tag(ctx,nonce,auth_key,enc_key,aad,aad_length,in,length,tag);
    if(ok)
    {
        memcpy(counter,tag,HAES_GCM_SIV_TAG_SIZE);
        counter[HAES_BLOCK_SIZE-1]|=0x80;
        ok=haes_gcm_siv_ctr32(ctx,enc_key,counter,in,out,length);
    }
    if(!ok)
    {
        hsecure_zero(tag,HAES_GCM_SIV_TAG_SIZE);
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
    }

    hsecure_zero(auth_key,sizeof(auth_key));
    hsecure_zero(enc_key,sizeof(enc_key));
    hsecure_zero(counter,sizeof(counter));
    return ok;
}

bool haes_gcm_siv_decrypt(const haes_gcm_siv_context_t *ctx,const uint8_t nonce[HAES_GCM_SIV_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HAES_GCM_SIV_TAG_SIZE],uint8_t *out)
{
    if(!haes_gcm_siv_context_valid(ctx) || (nonce==NULL) || (tag==NULL))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    if((aad_length>0) && (aad==NULL))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }

    uint8_t auth_key[HAES_BLOCK_SIZE];
    uint8_t enc_key[32]= {0};
    haes_gcm_siv_derive_key(ctx,nonce,auth_key,enc_key);

    uint8_t counter[HAES_BLOCK_SIZE];
    memcpy(counter,tag,HAES_GCM_SIV_TAG_SIZE);
    counter[HAES_BLOCK_SIZE-1]|=0x80;
    if(!haes_gcm_siv_ctr32(ctx,enc_key,counter,in,out,length))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        hsecure_zero(auth_key,sizeof(auth_key));
        hsecure_zero(enc_key,sizeof(enc_key));
        hsecure_zero(counter,sizeof(counter));
        return false;
    }

    uint8_t computed[HAES_GCM_SIV_TAG_SIZE]= {0};
    bool ok=haes_gcm_siv_tag(ctx,nonce,auth_key,enc_key,aad,aad_length,out,length,computed);
    if(ok)
    {
        ok=(hconstant_time_memcmp(computed,tag,HAES_GCM_SIV_TAG_SIZE)==0);
    }
    if(!ok && (length>0))
    {
        memset(out,0,length);
    }

    hsecure_zero(auth_key,sizeof(auth_key));
    hsecure_zero(enc_key,sizeof(enc_key));
    hsecure_zero(counter,sizeof(counter));
    hsecure_zero(computed,sizeof(computed));
    return ok;
}
