/***************************************************************
 * Name:      hrc5.c
 * Purpose:   实现hrc5接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* RC5-32/12分组密码，字按小端读写。 */
#include "hrc5.h"
#include "hsecurezero.h"
#include "string.h"

#define HRC5_32_P 0xB7E15163U
#define HRC5_32_Q 0x9E3779B9U

static uint32_t hrc5_rotl(uint32_t value,uint32_t shift)
{
    shift&=31U;
    return (value<<shift)|(value>>((32U-shift)&31U));
}

static uint32_t hrc5_rotr(uint32_t value,uint32_t shift)
{
    shift&=31U;
    return (value>>shift)|(value<<((32U-shift)&31U));
}

static uint32_t hrc5_load_le32(const uint8_t *p)
{
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}

static void hrc5_store_le32(uint32_t v,uint8_t *p)
{
    p[0]=(uint8_t)v;
    p[1]=(uint8_t)(v>>8);
    p[2]=(uint8_t)(v>>16);
    p[3]=(uint8_t)(v>>24);
}

int hrc5_set_key(const uint8_t *key,size_t key_length,hrc5_key_t *ctx)
{
    if((key==NULL) || (ctx==NULL) || (key_length<HRC5_MIN_KEY_SIZE) || (key_length>HRC5_MAX_KEY_SIZE))
    {
        return -1;
    }
    uint32_t l[64]= {0};
    size_t c=(key_length+3)/4;
    for(size_t i=0; i<key_length; i++)
    {
        l[i/4]|=(uint32_t)key[i]<<(8*(i%4));
    }
    size_t t=2*(HRC5_ROUNDS+1);
    ctx->s[0]=HRC5_32_P;
    for(size_t i=1; i<t; i++)
    {
        ctx->s[i]=ctx->s[i-1]+HRC5_32_Q;
    }
    size_t ii=0;
    size_t jj=0;
    uint32_t a=0;
    uint32_t b=0;
    size_t rounds=3*((t>c)?t:c);
    for(size_t i=0; i<rounds; i++)
    {
        a=ctx->s[ii]=hrc5_rotl(ctx->s[ii]+a+b,3);
        b=l[jj]=hrc5_rotl(l[jj]+a+b,a+b);
        ii=(ii+1)%t;
        jj=(jj+1)%c;
    }
    hsecure_zero(l,sizeof(l));
    hsecure_zero(&a,sizeof(a));
    hsecure_zero(&b,sizeof(b));
    return 0;
}

void hrc5_encrypt_block(const hrc5_key_t *ctx,const uint8_t in[HRC5_BLOCK_SIZE],uint8_t out[HRC5_BLOCK_SIZE])
{
    if((ctx==NULL) || (in==NULL) || (out==NULL))
    {
        return;
    }
    uint32_t a=hrc5_load_le32(in)+ctx->s[0];
    uint32_t b=hrc5_load_le32(in+4)+ctx->s[1];
    for(size_t i=0; i<HRC5_ROUNDS; i++)
    {
        a=hrc5_rotl(a^b,b)+ctx->s[2*i+2];
        b=hrc5_rotl(b^a,a)+ctx->s[2*i+3];
    }
    hrc5_store_le32(a,out);
    hrc5_store_le32(b,out+4);
}

void hrc5_decrypt_block(const hrc5_key_t *ctx,const uint8_t in[HRC5_BLOCK_SIZE],uint8_t out[HRC5_BLOCK_SIZE])
{
    if((ctx==NULL) || (in==NULL) || (out==NULL))
    {
        return;
    }
    uint32_t a=hrc5_load_le32(in);
    uint32_t b=hrc5_load_le32(in+4);
    for(size_t i=HRC5_ROUNDS; i>0; i--)
    {
        b=hrc5_rotr(b-ctx->s[2*i+1],a)^a;
        a=hrc5_rotr(a-ctx->s[2*i],b)^b;
    }
    a-=ctx->s[0];
    b-=ctx->s[1];
    hrc5_store_le32(a,out);
    hrc5_store_le32(b,out+4);
}

void hrc5_cbc_encrypt(const hrc5_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    (void)hrc5_cbc_encrypt_ex(ctx,iv,in,out,length,enc);
}

int hrc5_cbc_encrypt_ex(const hrc5_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL) || (iv==NULL) || ((length%HRC5_BLOCK_SIZE)!=0) || ((length>0) && ((in==NULL) || (out==NULL))))
    {
        return -1;
    }
    uint8_t chain[HRC5_BLOCK_SIZE];
    memcpy(chain,iv,sizeof(chain));
    for(size_t off=0; off<length; off+=HRC5_BLOCK_SIZE)
    {
        uint8_t block[HRC5_BLOCK_SIZE];
        if(enc)
        {
            memcpy(block,in+off,sizeof(block));
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i];
            }
            hrc5_encrypt_block(ctx,block,out+off);
            memcpy(chain,out+off,sizeof(chain));
        }
        else
        {
            hrc5_decrypt_block(ctx,in+off,block);
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i];
            }
            memcpy(chain,in+off,sizeof(chain));
            memcpy(out+off,block,sizeof(block));
        }
        hsecure_zero(block,sizeof(block));
    }
    hsecure_zero(chain,sizeof(chain));
    return 0;
}
