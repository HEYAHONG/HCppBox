/***************************************************************
 * Name:      haes_siv.c
 * Purpose:   实现AES-SIV接口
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
 * AES-SIV（RFC 5297）
 */

static bool haes_siv_encrypt_block(const void *ctx,const uint8_t in[HAES_BLOCK_SIZE],uint8_t out[HAES_BLOCK_SIZE])
{
    haes_encrypt(in,out,(const haes_key_t *)ctx);
    return true;
}

static void haes_siv_dbl(uint8_t block[HAES_BLOCK_SIZE])
{
    haead_block_double(block);
}

static void haes_siv_s2v(const haes_siv_context_t *ctx,const haes_siv_aad_t *aad,size_t aad_count,const uint8_t *plaintext,size_t length,uint8_t tag[HAES_SIV_TAG_SIZE])
{
    uint8_t d[HAES_BLOCK_SIZE]= {0};
    haead_cmac(haes_siv_encrypt_block,&ctx->mac_key,d,sizeof(d),d);

    for(size_t i=0; i<aad_count; i++)
    {
        haes_siv_dbl(d);
        if(aad[i].length>0)
        {
            uint8_t mac[HAES_BLOCK_SIZE];
            haead_cmac(haes_siv_encrypt_block,&ctx->mac_key,aad[i].data,aad[i].length,mac);
            for(size_t j=0; j<HAES_BLOCK_SIZE; j++)
            {
                d[j]^=mac[j];
            }
            hsecure_zero(mac,sizeof(mac));
        }
        else
        {
            uint8_t mac[HAES_BLOCK_SIZE];
            haead_cmac(haes_siv_encrypt_block,&ctx->mac_key,NULL,0,mac);
            for(size_t j=0; j<HAES_BLOCK_SIZE; j++)
            {
                d[j]^=mac[j];
            }
            hsecure_zero(mac,sizeof(mac));
        }
    }

    if(length>=HAES_BLOCK_SIZE)
    {
        haead_cmac_context_t cmac;
        haead_cmac_init(&cmac,haes_siv_encrypt_block,&ctx->mac_key);
        haead_cmac_update(&cmac,plaintext,length-HAEAD_BLOCK_SIZE);
        uint8_t last[HAES_BLOCK_SIZE];
        for(size_t i=0; i<HAES_BLOCK_SIZE; i++)
        {
            last[i]=(uint8_t)(plaintext[length-HAEAD_BLOCK_SIZE+i]^d[i]);
        }
        haead_cmac_update(&cmac,last,HAES_BLOCK_SIZE);
        haead_cmac_final(&cmac,tag);
        hsecure_zero(&cmac,sizeof(cmac));
        hsecure_zero(last,sizeof(last));
    }
    else
    {
        /*
         * 短于一个分组(含空明文): T = dbl(D) XOR pad(P),
         * pad(P) = P || 0x80 || 0...0；空明文的 pad("") 为 0x80 || 0^15。
         */
        uint8_t t[HAES_BLOCK_SIZE]= {0};
        if(length>0)
        {
            memcpy(t,plaintext,length);
        }
        t[length]=0x80;
        haes_siv_dbl(d);
        for(size_t i=0; i<HAES_BLOCK_SIZE; i++)
        {
            t[i]^=d[i];
        }
        haead_cmac(haes_siv_encrypt_block,&ctx->mac_key,t,HAES_BLOCK_SIZE,tag);
        hsecure_zero(t,sizeof(t));
    }

    hsecure_zero(d,sizeof(d));
}

static bool haes_siv_context_valid(const haes_siv_context_t *ctx)
{
    return (ctx!=NULL) && ((ctx->bits==128) || (ctx->bits==192) || (ctx->bits==256));
}

int haes_siv_set_key(haes_siv_context_t *ctx,const uint8_t *userKey,const int bits)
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
    size_t half_length=(size_t)bits/8;
    int result=haes_set_encrypt_key(userKey,bits,&ctx->mac_key);
    if(result==0)
    {
        result=haes_set_encrypt_key(userKey+half_length,bits,&ctx->ctr_key);
    }
    if(result!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    ctx->bits=bits;
    return 0;
}

bool haes_siv_encrypt(const haes_siv_context_t *ctx,const haes_siv_aad_t *aad,size_t aad_count,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAES_SIV_TAG_SIZE])
{
    if((tag==NULL) || !haes_siv_context_valid(ctx) || (aad_count>125) || ((aad_count>0) && (aad==NULL)))
    {
        if(tag!=NULL)
        {
            hsecure_zero(tag,HAES_SIV_TAG_SIZE);
        }
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    for(size_t i=0; i<aad_count; i++)
    {
        if((aad[i].length>0) && (aad[i].data==NULL))
        {
            hsecure_zero(tag,HAES_SIV_TAG_SIZE);
            if((out!=NULL) && (length>0))
            {
                memset(out,0,length);
            }
            return false;
        }
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        hsecure_zero(tag,HAES_SIV_TAG_SIZE);
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }

    haes_siv_s2v(ctx,aad,aad_count,in,length,tag);

    uint8_t iv[HAES_BLOCK_SIZE];
    memcpy(iv,tag,HAES_BLOCK_SIZE);
    iv[8]&=0x7f;
    iv[12]&=0x7f;
    haes_ctr_crypt(in,out,length,&ctx->ctr_key,iv);
    hsecure_zero(iv,sizeof(iv));
    return true;
}

bool haes_siv_decrypt(const haes_siv_context_t *ctx,const haes_siv_aad_t *aad,size_t aad_count,const uint8_t *in,size_t length,const uint8_t tag[HAES_SIV_TAG_SIZE],uint8_t *out)
{
    if(!haes_siv_context_valid(ctx) || (tag==NULL) || (aad_count>125) || ((aad_count>0) && (aad==NULL)))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }
    for(size_t i=0; i<aad_count; i++)
    {
        if((aad[i].length>0) && (aad[i].data==NULL))
        {
            if((out!=NULL) && (length>0))
            {
                memset(out,0,length);
            }
            return false;
        }
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
        return false;
    }

    uint8_t iv[HAES_BLOCK_SIZE];
    memcpy(iv,tag,HAES_BLOCK_SIZE);
    iv[8]&=0x7f;
    iv[12]&=0x7f;
    haes_ctr_crypt(in,out,length,&ctx->ctr_key,iv);
    hsecure_zero(iv,sizeof(iv));

    uint8_t computed[HAES_SIV_TAG_SIZE];
    haes_siv_s2v(ctx,aad,aad_count,out,length,computed);
    bool ok=(hconstant_time_memcmp(computed,tag,HAES_SIV_TAG_SIZE)==0);
    if(!ok && (length>0))
    {
        memset(out,0,length);
    }
    hsecure_zero(computed,sizeof(computed));
    return ok;
}
