/***************************************************************
 * Name:      hidea.c
 * Purpose:   实现hidea接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* IDEA分组密码，密钥扩展与加解密依据原始IDEA设计。 */
#include "hidea.h"
#include "hsecurezero.h"
#include "string.h"

static uint16_t hidea_mul(uint16_t a,uint16_t b)
{
    uint32_t ul=(uint32_t)a*b;
    if(ul!=0)
    {
        uint32_t r=(ul&0xFFFFU)-(ul>>16);
        r-=(r>>16);
        return (uint16_t)r;
    }
    return (uint16_t)(1U-(uint32_t)a-(uint32_t)b);
}

static uint16_t hidea_inverse(uint16_t x)
{
    int32_t n1,n2,q,r,b1,b2,t;
    if(x==0)
    {
        return 0;
    }
    n1=0x10001;
    n2=x;
    b2=1;
    b1=0;
    do
    {
        r=n1%n2;
        q=(n1-r)/n2;
        if(r==0)
        {
            if(b2<0)
            {
                b2=0x10001+b2;
            }
        }
        else
        {
            n1=n2;
            n2=r;
            t=b2;
            b2=b1-q*b2;
            b1=t;
        }
    }
    while(r!=0);
    return (uint16_t)b2;
}

static void hidea_crypt(const uint16_t *ks,uint16_t x[4])
{
    uint16_t x1=x[0];
    uint16_t x2=x[1];
    uint16_t x3=x[2];
    uint16_t x4=x[3];
    for(size_t r=0; r<8; r++)
    {
        const uint16_t *k=&ks[r*6];
        x1=hidea_mul(x1,k[0]);
        x2=(uint16_t)(x2+k[1]);
        x3=(uint16_t)(x3+k[2]);
        x4=hidea_mul(x4,k[3]);
        uint16_t t0=hidea_mul((uint16_t)(x1^x3),k[4]);
        uint16_t t1=hidea_mul((uint16_t)(t0+(uint16_t)(x2^x4)),k[5]);
        t0=(uint16_t)(t0+t1);
        x1^=t1;
        x4^=t0;
        uint16_t next_x2=(uint16_t)(x3^t1);
        uint16_t next_x3=(uint16_t)(x2^t0);
        x2=next_x2;
        x3=next_x3;
    }
    x1=hidea_mul(x1,ks[48]);
    uint16_t t0=(uint16_t)(x3+ks[49]);
    uint16_t t1=(uint16_t)(x2+ks[50]);
    x4=hidea_mul(x4,ks[51]);
    x[0]=x1;
    x[1]=t0;
    x[2]=t1;
    x[3]=x4;
}

int hidea_set_key(const uint8_t key[HIDEA_KEY_SIZE],hidea_key_t *ctx)
{
    if((key==NULL) || (ctx==NULL))
    {
        return -1;
    }
    for(size_t i=0; i<8; i++)
    {
        ctx->enc[i]=(uint16_t)(((uint16_t)key[i*2]<<8)|key[i*2+1]);
    }
    size_t kt=8;
    size_t kf=0;
    for(size_t i=0; i<6; i++)
    {
        uint16_t r0,r1,r2;
        r2=ctx->enc[kf+1];
        r1=ctx->enc[kf+2];
        ctx->enc[kt++]=(uint16_t)((r2<<9)|(r1>>7));
        r0=ctx->enc[kf+3];
        ctx->enc[kt++]=(uint16_t)((r1<<9)|(r0>>7));
        r1=ctx->enc[kf+4];
        ctx->enc[kt++]=(uint16_t)((r0<<9)|(r1>>7));
        r0=ctx->enc[kf+5];
        ctx->enc[kt++]=(uint16_t)((r1<<9)|(r0>>7));
        if(i>=5)
        {
            break;
        }
        r1=ctx->enc[kf+6];
        ctx->enc[kt++]=(uint16_t)((r0<<9)|(r1>>7));
        r0=ctx->enc[kf+7];
        ctx->enc[kt++]=(uint16_t)((r1<<9)|(r0>>7));
        r1=ctx->enc[kf+0];
        ctx->enc[kt++]=(uint16_t)((r0<<9)|(r1>>7));
        ctx->enc[kt++]=(uint16_t)((r1<<9)|(r2>>7));
        kf+=8;
    }
    size_t tp=0;
    int32_t fp=8*6;
    for(size_t r=0; r<9; r++)
    {
        ctx->dec[tp++]=hidea_inverse(ctx->enc[fp+0]);
        ctx->dec[tp++]=(uint16_t)(0x10000U-(uint32_t)ctx->enc[fp+2]);
        ctx->dec[tp++]=(uint16_t)(0x10000U-(uint32_t)ctx->enc[fp+1]);
        ctx->dec[tp++]=hidea_inverse(ctx->enc[fp+3]);
        if(r==8)
        {
            break;
        }
        fp-=6;
        ctx->dec[tp++]=ctx->enc[fp+4];
        ctx->dec[tp++]=ctx->enc[fp+5];
    }
    uint16_t t=ctx->dec[1];
    ctx->dec[1]=ctx->dec[2];
    ctx->dec[2]=t;
    t=ctx->dec[49];
    ctx->dec[49]=ctx->dec[50];
    ctx->dec[50]=t;
    return 0;
}

void hidea_encrypt_block(const hidea_key_t *ctx,const uint8_t in[HIDEA_BLOCK_SIZE],uint8_t out[HIDEA_BLOCK_SIZE])
{
    if((ctx==NULL) || (in==NULL) || (out==NULL))
    {
        return;
    }
    uint16_t x[4];
    for(size_t i=0; i<4; i++)
    {
        x[i]=(uint16_t)(((uint16_t)in[i*2]<<8)|in[i*2+1]);
    }
    hidea_crypt(ctx->enc,x);
    for(size_t i=0; i<4; i++)
    {
        out[i*2]=(uint8_t)(x[i]>>8);
        out[i*2+1]=(uint8_t)x[i];
    }
    hsecure_zero(x,sizeof(x));
}

void hidea_decrypt_block(const hidea_key_t *ctx,const uint8_t in[HIDEA_BLOCK_SIZE],uint8_t out[HIDEA_BLOCK_SIZE])
{
    if((ctx==NULL) || (in==NULL) || (out==NULL))
    {
        return;
    }
    uint16_t x[4];
    for(size_t i=0; i<4; i++)
    {
        x[i]=(uint16_t)(((uint16_t)in[i*2]<<8)|in[i*2+1]);
    }
    hidea_crypt(ctx->dec,x);
    for(size_t i=0; i<4; i++)
    {
        out[i*2]=(uint8_t)(x[i]>>8);
        out[i*2+1]=(uint8_t)x[i];
    }
    hsecure_zero(x,sizeof(x));
}

void hidea_cbc_encrypt(const hidea_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    (void)hidea_cbc_encrypt_ex(ctx,iv,in,out,length,enc);
}

int hidea_cbc_encrypt_ex(const hidea_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL) || (iv==NULL) || ((length%HIDEA_BLOCK_SIZE)!=0) || ((length>0) && ((in==NULL) || (out==NULL))))
    {
        return -1;
    }
    uint8_t chain[HIDEA_BLOCK_SIZE];
    memcpy(chain,iv,sizeof(chain));
    for(size_t off=0; off<length; off+=HIDEA_BLOCK_SIZE)
    {
        uint8_t block[HIDEA_BLOCK_SIZE];
        if(enc)
        {
            memcpy(block,in+off,sizeof(block));
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i];
            }
            hidea_encrypt_block(ctx,block,out+off);
            memcpy(chain,out+off,sizeof(chain));
        }
        else
        {
            hidea_decrypt_block(ctx,in+off,block);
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
