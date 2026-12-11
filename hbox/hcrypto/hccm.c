/***************************************************************
 * Name:      hccm.c
 * Purpose:   实现hccm接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hccm.h"

#define HCCM_BLOCK_SIZE HAES_BLOCK_SIZE

static void hccm_xor_block(uint8_t *dst,const uint8_t *a,const uint8_t *b)
{
    for(size_t i=0; i<HCCM_BLOCK_SIZE; i++)
    {
        dst[i]=a[i]^b[i];
    }
}

static void hccm_mac_block(const hccm_context_t *ctx,uint8_t state[HCCM_BLOCK_SIZE],uint8_t block[HCCM_BLOCK_SIZE])
{
    uint8_t input[HCCM_BLOCK_SIZE];
    hccm_xor_block(input,state,block);
    haes_encrypt(input,state,&ctx->key);
}

static void hccm_mac_bytes(const hccm_context_t *ctx,uint8_t state[HCCM_BLOCK_SIZE],uint8_t partial[HCCM_BLOCK_SIZE],size_t *used,const uint8_t *data,size_t length)
{
    while(length>0)
    {
        partial[*used]=*data;
        (*used)++;
        data++;
        length--;
        if(*used==HCCM_BLOCK_SIZE)
        {
            hccm_mac_block(ctx,state,partial);
            *used=0;
        }
    }
}

static void hccm_mac_flush(const hccm_context_t *ctx,uint8_t state[HCCM_BLOCK_SIZE],uint8_t partial[HCCM_BLOCK_SIZE],size_t *used)
{
    if(*used>0)
    {
        memset(partial+*used,0,HCCM_BLOCK_SIZE-*used);
        hccm_mac_block(ctx,state,partial);
        *used=0;
    }
}

static void hccm_ctr_crypt(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,size_t counter,uint8_t *data,size_t length)
{
    size_t l=15-nonce_length;
    uint8_t a[HCCM_BLOCK_SIZE];
    uint8_t s[HCCM_BLOCK_SIZE];
    while(length>0)
    {
        memset(a,0,sizeof(a));
        a[0]=(uint8_t)(l-1);
        memcpy(a+1,nonce,nonce_length);
        for(size_t i=0; i<l; i++)
        {
            a[HCCM_BLOCK_SIZE-1-i]=(uint8_t)((uint64_t)counter>>(8*i));
        }
        haes_encrypt(a,s,&ctx->key);
        size_t count=length>HCCM_BLOCK_SIZE?HCCM_BLOCK_SIZE:length;
        for(size_t i=0; i<count; i++)
        {
            data[i]^=s[i];
        }
        data+=count;
        length-=count;
        counter++;
    }
    memset(a,0,sizeof(a));
    memset(s,0,sizeof(s));
}

int hccm_set_key(hccm_context_t *ctx,const uint8_t *userKey,const int bits,const size_t tag_length)
{
    if((ctx==NULL) || (userKey==NULL))
    {
        return -1;
    }
    if((tag_length < HCCM_TAG_SIZE_MIN) || (tag_length > HCCM_TAG_SIZE_MAX) || ((tag_length%2)!=0))
    {
        return -1;
    }
    if((bits!=128) && (bits!=192) && (bits!=256))
    {
        return -1;
    }
    if(haes_set_encrypt_key(userKey,bits,&ctx->key)!=0)
    {
        return -1;
    }
    ctx->tag_length=tag_length;
    return 0;
}

static bool hccm_core(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,const uint8_t *tag,bool encrypt)
{
    if((ctx==NULL) || (nonce==NULL) || (tag==NULL))
    {
        return false;
    }
    if((nonce_length<7) || (nonce_length>13))
    {
        return false;
    }
    /*
     * RFC 3610: AAD长度小于0xFF00时使用2字节编码，否则使用
     * 0xFF 0xFE + 4字节编码；超出4字节范围直接拒绝。
     */
#if SIZE_MAX > 0xFFFFFFFFu
    if(aad_length>0xFFFFFFFFu)
    {
        return false;
    }
#endif
    if((aad_length>0) && (aad==NULL))
    {
        return false;
    }
    if(length>0)
    {
        if((in==NULL) || (out==NULL))
        {
            return false;
        }
    }
    size_t l=15-nonce_length;
    if((l<sizeof(size_t)) && (length >= ((size_t)1<<(8*l))))
    {
        return false;
    }
    uint8_t state[HCCM_BLOCK_SIZE];
    uint8_t partial[HCCM_BLOCK_SIZE];
    uint8_t b0[HCCM_BLOCK_SIZE];
    size_t used=0;
    const uint8_t *plaintext=in;
    if(!encrypt)
    {
        if(length>0)
        {
            memcpy(out,in,length);
            hccm_ctr_crypt(ctx,nonce,nonce_length,1,out,length);
        }
        plaintext=out;
    }
    memset(state,0,sizeof(state));
    memset(partial,0,sizeof(partial));
    memset(b0,0,sizeof(b0));
    b0[0]=(uint8_t)(((aad_length>0)?0x40:0)|(((ctx->tag_length-2)/2)<<3)|(l-1));
    memcpy(b0+1,nonce,nonce_length);
    for(size_t i=0; i<l; i++)
    {
        b0[HCCM_BLOCK_SIZE-1-i]=(uint8_t)((uint64_t)length>>(8*i));
    }
    hccm_mac_bytes(ctx,state,partial,&used,b0,sizeof(b0));
    if(aad_length>0)
    {
        uint8_t length_bytes[6];
        size_t length_bytes_length=0;
        if(aad_length < 0xFF00)
        {
            length_bytes[0]=(uint8_t)(aad_length>>8);
            length_bytes[1]=(uint8_t)aad_length;
            length_bytes_length=2;
        }
        else
        {
            length_bytes[0]=0xFF;
            length_bytes[1]=0xFE;
            length_bytes[2]=(uint8_t)(aad_length>>24);
            length_bytes[3]=(uint8_t)(aad_length>>16);
            length_bytes[4]=(uint8_t)(aad_length>>8);
            length_bytes[5]=(uint8_t)aad_length;
            length_bytes_length=6;
        }
        hccm_mac_bytes(ctx,state,partial,&used,length_bytes,length_bytes_length);
        hccm_mac_bytes(ctx,state,partial,&used,aad,aad_length);
        hccm_mac_flush(ctx,state,partial,&used);
    }
    if(length>0)
    {
        hccm_mac_bytes(ctx,state,partial,&used,plaintext,length);
        hccm_mac_flush(ctx,state,partial,&used);
    }
    uint8_t s0[HCCM_BLOCK_SIZE];
    memset(b0,0,sizeof(b0));
    b0[0]=(uint8_t)(l-1);
    memcpy(b0+1,nonce,nonce_length);
    haes_encrypt(b0,s0,&ctx->key);
    uint8_t computed[HCCM_TAG_SIZE_MAX];
    for(size_t i=0; i<ctx->tag_length; i++)
    {
        computed[i]=state[i]^s0[i];
    }
    bool ok=true;
    if(encrypt)
    {
        memcpy((uint8_t *)tag,computed,ctx->tag_length);
        if(length>0)
        {
            memcpy(out,in,length);
            hccm_ctr_crypt(ctx,nonce,nonce_length,1,out,length);
        }
    }
    else
    {
        uint8_t diff=0;
        for(size_t i=0; i<ctx->tag_length; i++)
        {
            diff|=(uint8_t)(computed[i]^tag[i]);
        }
        ok=(diff==0);
        if(!ok && (length>0))
        {
            memset(out,0,length);
        }
    }
    memset(state,0,sizeof(state));
    memset(partial,0,sizeof(partial));
    memset(b0,0,sizeof(b0));
    memset(s0,0,sizeof(s0));
    memset(computed,0,sizeof(computed));
    return ok;
}

bool hccm_encrypt(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag)
{
    return hccm_core(ctx,nonce,nonce_length,aad,aad_length,in,length,out,tag,true);
}

bool hccm_decrypt(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out)
{
    return hccm_core(ctx,nonce,nonce_length,aad,aad_length,in,length,out,tag,false);
}
