/***************************************************************
 * Name:      hwhirlpool.c
 * Purpose:   实现hwhirlpool接口（ISO 10118-3）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hwhirlpool.h"

static const uint8_t hwhirlpool_sbox[256] =
{
    0x18, 0x23, 0xC6, 0xE8, 0x87, 0xB8, 0x01, 0x4F,
    0x36, 0xA6, 0xD2, 0xF5, 0x79, 0x6F, 0x91, 0x52,
    0x60, 0xBC, 0x9B, 0x8E, 0xA3, 0x0C, 0x7B, 0x35,
    0x1D, 0xE0, 0xD7, 0xC2, 0x2E, 0x4B, 0xFE, 0x57,
    0x15, 0x77, 0x37, 0xE5, 0x9F, 0xF0, 0x4A, 0xDA,
    0x58, 0xC9, 0x29, 0x0A, 0xB1, 0xA0, 0x6B, 0x85,
    0xBD, 0x5D, 0x10, 0xF4, 0xCB, 0x3E, 0x05, 0x67,
    0xE4, 0x27, 0x41, 0x8B, 0xA7, 0x7D, 0x95, 0xD8,
    0xFB, 0xEE, 0x7C, 0x66, 0xDD, 0x17, 0x47, 0x9E,
    0xCA, 0x2D, 0xBF, 0x07, 0xAD, 0x5A, 0x83, 0x33,
    0x63, 0x02, 0xAA, 0x71, 0xC8, 0x19, 0x49, 0xD9,
    0xF2, 0xE3, 0x5B, 0x88, 0x9A, 0x26, 0x32, 0xB0,
    0xE9, 0x0F, 0xD5, 0x80, 0xBE, 0xCD, 0x34, 0x48,
    0xFF, 0x7A, 0x90, 0x5F, 0x20, 0x68, 0x1A, 0xAE,
    0xB4, 0x54, 0x93, 0x22, 0x64, 0xF1, 0x73, 0x12,
    0x40, 0x08, 0xC3, 0xEC, 0xDB, 0xA1, 0x8D, 0x3D,
    0x97, 0x00, 0xCF, 0x2B, 0x76, 0x82, 0xD6, 0x1B,
    0xB5, 0xAF, 0x6A, 0x50, 0x45, 0xF3, 0x30, 0xEF,
    0x3F, 0x55, 0xA2, 0xEA, 0x65, 0xBA, 0x2F, 0xC0,
    0xDE, 0x1C, 0xFD, 0x4D, 0x92, 0x75, 0x06, 0x8A,
    0xB2, 0xE6, 0x0E, 0x1F, 0x62, 0xD4, 0xA8, 0x96,
    0xF9, 0xC5, 0x25, 0x59, 0x84, 0x72, 0x39, 0x4C,
    0x5E, 0x78, 0x38, 0x8C, 0xD1, 0xA5, 0xE2, 0x61,
    0xB3, 0x21, 0x9C, 0x1E, 0x43, 0xC7, 0xFC, 0x04,
    0x51, 0x99, 0x6D, 0x0D, 0xFA, 0xDF, 0x7E, 0x24,
    0x3B, 0xAB, 0xCE, 0x11, 0x8F, 0x4E, 0xB7, 0xEB,
    0x3C, 0x81, 0x94, 0xF7, 0xB9, 0x13, 0x2C, 0xD3,
    0xE7, 0x6E, 0xC4, 0x03, 0x56, 0x44, 0x7F, 0xA9,
    0x2A, 0xBB, 0xC1, 0x53, 0xDC, 0x0B, 0x9D, 0x6C,
    0x31, 0x74, 0xF6, 0x46, 0xAC, 0x89, 0x14, 0xE1,
    0x16, 0x3A, 0x69, 0x09, 0x70, 0xB6, 0xD0, 0xED,
    0xCC, 0x42, 0x98, 0xA4, 0x28, 0x5C, 0xF8, 0x86,
};

/* GF(2^8)乘法，模多项式0x11D */
static uint8_t hwhirlpool_mul(uint8_t a,uint8_t b)
{
    uint8_t result=0;
    while(b!=0)
    {
        if((b&1)!=0)
        {
            result^=a;
        }
        {
            uint8_t high=(uint8_t)(a&0x80);
            a=(uint8_t)(a<<1);
            if(high!=0)
            {
                a^=0x1D;
            }
        }
        b>>=1;
    }
    return result;
}

/* rho轮变换：gamma、pi与theta */
static void hwhirlpool_rho(uint8_t output[64],const uint8_t input[64])
{
    static const uint8_t coefficient[8]= {1,1,4,1,8,5,2,9};
    for(size_t row=0; row<8; row++)
    {
        for(size_t column=0; column<8; column++)
        {
            uint8_t value=0;
            for(size_t j=0; j<8; j++)
            {
                uint8_t s=hwhirlpool_sbox[input[((row-j)&7)*8+j]];
                value^=hwhirlpool_mul(s,coefficient[(column-j)&7]);
            }
            output[row*8+column]=value;
        }
    }
}

static void hwhirlpool_block(hwhirlpool_context_t *ctx,const uint8_t block[64])
{
    uint8_t key[64];
    uint8_t state[64];
    uint8_t temp[64];

    memcpy(key,ctx->state,sizeof(key));
    for(size_t i=0; i<64; i++)
    {
        state[i]=(uint8_t)(key[i]^block[i]);
    }

    for(size_t round=0; round<10; round++)
    {
        hwhirlpool_rho(temp,key);
        for(size_t i=0; i<8; i++)
        {
            temp[i]^=hwhirlpool_sbox[round*8+i];
        }
        memcpy(key,temp,sizeof(key));

        hwhirlpool_rho(temp,state);
        for(size_t i=0; i<64; i++)
        {
            temp[i]^=key[i];
        }
        memcpy(state,temp,sizeof(state));
    }

    for(size_t i=0; i<64; i++)
    {
        ctx->state[i]^=(uint8_t)(state[i]^block[i]);
    }

    memset(key,0,sizeof(key));
    memset(state,0,sizeof(state));
    memset(temp,0,sizeof(temp));
}

static void hwhirlpool_add_bits(hwhirlpool_context_t *ctx,size_t length)
{
    uint64_t add[4];
    uint64_t carry=0;
    add[0]=(uint64_t)length<<3;
    add[1]=(uint64_t)length>>61;
    add[2]=0;
    add[3]=0;
    for(size_t i=0; i<4; i++)
    {
        uint64_t sum=ctx->bits[i]+add[i];
        uint64_t carry1=(sum<ctx->bits[i])?1:0;
        uint64_t sum2=sum+carry;
        uint64_t carry2=(sum2<sum)?1:0;
        ctx->bits[i]=sum2;
        carry=(carry1|carry2);
    }
}

int hwhirlpool_starts(hwhirlpool_context_t *ctx)
{
    if(ctx==NULL)
    {
        return -1;
    }
    memset(ctx,0,sizeof(hwhirlpool_context_t));
    return 0;
}

int hwhirlpool_update(hwhirlpool_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(ilen==0)
    {
        return 0;
    }
    if(input==NULL)
    {
        return -1;
    }
    hwhirlpool_add_bits(ctx,ilen);
    while(ilen>0)
    {
        size_t left=sizeof(ctx->buffer)-ctx->index;
        size_t copy=(ilen<left)?ilen:left;
        memcpy(ctx->buffer+ctx->index,input,copy);
        ctx->index+=copy;
        input+=copy;
        ilen-=copy;
        if(ctx->index==sizeof(ctx->buffer))
        {
            hwhirlpool_block(ctx,ctx->buffer);
            ctx->index=0;
        }
    }
    return 0;
}

int hwhirlpool_finish(hwhirlpool_context_t *ctx,hwhirlpool_whirlpool_t output)
{
    if(ctx==NULL || output==NULL)
    {
        return -1;
    }
    size_t used=ctx->index;
    ctx->buffer[used++]=0x80;
    if(used>(sizeof(ctx->buffer)-32))
    {
        memset(ctx->buffer+used,0,sizeof(ctx->buffer)-used);
        hwhirlpool_block(ctx,ctx->buffer);
        used=0;
    }
    memset(ctx->buffer+used,0,(sizeof(ctx->buffer)-32)-used);
    for(size_t i=0; i<4; i++)
    {
        uint64_t value=ctx->bits[i];
        for(size_t j=0; j<8; j++)
        {
            ctx->buffer[sizeof(ctx->buffer)-1-(i*8+j)]=(uint8_t)(value>>(8*j));
        }
    }
    hwhirlpool_block(ctx,ctx->buffer);
    memcpy(output,ctx->state,sizeof(hwhirlpool_whirlpool_t));
    return 0;
}

int hwhirlpool(const uint8_t *input,size_t ilen,hwhirlpool_whirlpool_t output)
{
    if(output==NULL)
    {
        return -1;
    }
    hwhirlpool_context_t ctx;
    int ret=hwhirlpool_starts(&ctx);
    if(ret==0)
    {
        ret=hwhirlpool_update(&ctx,input,ilen);
    }
    if(ret==0)
    {
        ret=hwhirlpool_finish(&ctx,output);
    }
    return ret;
}
