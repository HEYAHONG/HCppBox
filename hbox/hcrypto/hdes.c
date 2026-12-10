/***************************************************************
 * Name:      hdes.c
 * Purpose:   实现hdes接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hdes.h"

static const uint8_t hdes_ip[64]={
58,50,42,34,26,18,10,2,60,52,44,36,28,20,12,4,
62,54,46,38,30,22,14,6,64,56,48,40,32,24,16,8,
57,49,41,33,25,17,9,1,59,51,43,35,27,19,11,3,
61,53,45,37,29,21,13,5,63,55,47,39,31,23,15,7};
static const uint8_t hdes_fp[64]={
40,8,48,16,56,24,64,32,39,7,47,15,55,23,63,31,
38,6,46,14,54,22,62,30,37,5,45,13,53,21,61,29,
36,4,44,12,52,20,60,28,35,3,43,11,51,19,59,27,
34,2,42,10,50,18,58,26,33,1,41,9,49,17,57,25};
static const uint8_t hdes_e[48]={
32,1,2,3,4,5,4,5,6,7,8,9,8,9,10,11,12,13,
12,13,14,15,16,17,16,17,18,19,20,21,20,21,22,23,24,25,
24,25,26,27,28,29,28,29,30,31,32,1};
static const uint8_t hdes_p[32]={
16,7,20,21,29,12,28,17,1,15,23,26,5,18,31,10,
2,8,24,14,32,27,3,9,19,13,30,6,22,11,4,25};
static const uint8_t hdes_pc1[56]={
57,49,41,33,25,17,9,1,58,50,42,34,26,18,10,2,
59,51,43,35,27,19,11,3,60,52,44,36,63,55,47,39,
31,23,15,7,62,54,46,38,30,22,14,6,61,53,45,37,
29,21,13,5,28,20,12,4};
static const uint8_t hdes_pc2[48]={
14,17,11,24,1,5,3,28,15,6,21,10,23,19,12,4,
26,8,16,7,27,20,13,2,41,52,31,37,47,55,30,40,
51,45,33,48,44,49,39,56,34,53,46,42,50,36,29,32};
static const uint8_t hdes_shifts[16]={1,1,2,2,2,2,2,2,1,2,2,2,2,2,2,1};
static const uint8_t hdes_sbox[8][64]={
{14,4,13,1,2,15,11,8,3,10,6,12,5,9,0,7,0,15,7,4,14,2,13,1,10,6,12,11,9,5,3,8,4,1,14,8,13,6,2,11,15,12,9,7,3,10,5,0,15,12,8,2,4,9,1,7,5,11,3,14,10,0,6,13},
{15,1,8,14,6,11,3,4,9,7,2,13,12,0,5,10,3,13,4,7,15,2,8,14,12,0,1,10,6,9,11,5,0,14,7,11,10,4,13,1,5,8,12,6,9,3,2,15,13,8,10,1,3,15,4,2,11,6,7,12,0,5,14,9},
{10,0,9,14,6,3,15,5,1,13,12,7,11,4,2,8,13,7,0,9,3,4,6,10,2,8,5,14,12,11,15,1,13,6,4,9,8,15,3,0,11,1,2,12,5,10,14,7,1,10,13,0,6,9,8,7,4,15,14,3,11,5,2,12},
{7,13,14,3,0,6,9,10,1,2,8,5,11,12,4,15,13,8,11,5,6,15,0,3,4,7,2,12,1,10,14,9,10,6,9,0,12,11,7,13,15,1,3,14,5,2,8,4,3,15,0,6,10,1,13,8,9,4,5,11,12,7,2,14},
{2,12,4,1,7,10,11,6,8,5,3,15,13,0,14,9,14,11,2,12,4,7,13,1,5,0,15,10,3,9,8,6,4,2,1,11,10,13,7,8,15,9,12,5,6,3,0,14,11,8,12,7,1,14,2,13,6,15,0,9,10,4,5,3},
{12,1,10,15,9,2,6,8,0,13,3,4,14,7,5,11,10,15,4,2,7,12,9,5,6,1,13,14,0,11,3,8,9,14,15,5,2,8,12,3,7,0,4,10,1,13,11,6,4,3,2,12,9,5,15,10,11,14,1,7,6,0,8,13},
{4,11,2,14,15,0,8,13,3,12,9,7,5,10,6,1,13,0,11,7,4,9,1,10,14,3,5,12,2,15,8,6,1,4,11,13,12,3,7,14,10,15,6,8,0,5,9,2,6,11,13,8,1,4,10,7,9,5,0,15,14,2,3,12},
{13,2,8,4,6,15,11,1,10,9,3,14,5,0,12,7,1,15,13,8,10,3,7,4,12,5,6,11,0,14,9,2,7,11,4,1,9,12,14,2,0,6,10,13,15,3,5,8,2,1,14,7,4,10,8,13,15,12,9,0,3,5,6,11}};

static uint64_t hdes_permute(uint64_t value,const uint8_t *table,size_t count,size_t input_bits)
{
    uint64_t result=0;
    for(size_t i=0; i<count; i++)
    {
        result=(result<<1)|((value>>(input_bits-table[i]))&1);
    }
    return result;
}

static uint64_t hdes_bytes_to_u64(const uint8_t in[8])
{
    uint64_t v=0;
    for(size_t i=0; i<8; i++) v=(v<<8)|in[i];
    return v;
}

static void hdes_u64_to_bytes(uint64_t v,uint8_t out[8])
{
    for(size_t i=0; i<8; i++) out[7-i]=(uint8_t)(v>>(i*8));
}

int hdes_set_key(const uint8_t key[HDES_KEY_SIZE],hdes_key_t *ctx)
{
    if((key==NULL) || (ctx==NULL)) return -1;
    uint64_t k=hdes_bytes_to_u64(key);
    uint64_t pc1=hdes_permute(k,hdes_pc1,56,64);
    uint32_t c=(uint32_t)((pc1>>28)&0x0FFFFFFF);
    uint32_t d=(uint32_t)(pc1&0x0FFFFFFF);
    for(size_t i=0; i<16; i++)
    {
        for(uint8_t s=0; s<hdes_shifts[i]; s++)
        {
            c=((c<<1)|(c>>27))&0x0FFFFFFF;
            d=((d<<1)|(d>>27))&0x0FFFFFFF;
        }
        uint64_t cd=((uint64_t)c<<28)|d;
        ctx->subkeys[i]=hdes_permute(cd,hdes_pc2,48,56);
    }
    return 0;
}

static uint32_t hdes_f(uint32_t r,uint64_t subkey)
{
    uint64_t expanded=hdes_permute(r,hdes_e,48,32);
    uint64_t x=expanded^subkey;
    uint32_t out=0;
    for(size_t i=0; i<8; i++)
    {
        uint8_t six=(uint8_t)((x>>(42-i*6))&0x3F);
        uint8_t row=(uint8_t)(((six&0x20)>>4)|(six&1));
        uint8_t col=(uint8_t)((six>>1)&0x0F);
        out=(out<<4)|hdes_sbox[i][row*16+col];
    }
    return (uint32_t)hdes_permute(out,hdes_p,32,32);
}

void hdes_encrypt_block(const hdes_key_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    uint64_t block=hdes_permute(hdes_bytes_to_u64(in),hdes_ip,64,64);
    uint32_t l=(uint32_t)(block>>32);
    uint32_t r=(uint32_t)block;
    for(size_t i=0; i<16; i++)
    {
        uint32_t t=r;
        r=l^hdes_f(r,ctx->subkeys[i]);
        l=t;
    }
    uint64_t pre=((uint64_t)r<<32)|l;
    hdes_u64_to_bytes(hdes_permute(pre,hdes_fp,64,64),out);
}

void hdes_decrypt_block(const hdes_key_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    uint64_t block=hdes_permute(hdes_bytes_to_u64(in),hdes_ip,64,64);
    uint32_t l=(uint32_t)(block>>32);
    uint32_t r=(uint32_t)block;
    for(size_t i=0; i<16; i++)
    {
        uint32_t t=r;
        r=l^hdes_f(r,ctx->subkeys[15-i]);
        l=t;
    }
    uint64_t pre=((uint64_t)r<<32)|l;
    hdes_u64_to_bytes(hdes_permute(pre,hdes_fp,64,64),out);
}

static void hdes_xor_block(uint8_t *a,const uint8_t *b)
{
    for(size_t i=0; i<8; i++) a[i]^=b[i];
}

void hdes_cbc_encrypt(const hdes_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    (void)hdes_cbc_encrypt_ex(ctx,iv,in,out,length,enc);
}

int hdes_cbc_encrypt_ex(const hdes_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL) || (iv==NULL) || ((length%HDES_BLOCK_SIZE)!=0) || ((length>0) && ((in==NULL) || (out==NULL))))
    {
        return -1;
    }
    uint8_t chain[8];
    memcpy(chain,iv,8);
    for(size_t off=0; off<length; off+=8)
    {
        if(enc)
        {
            uint8_t block[8];
            memcpy(block,in+off,8);
            hdes_xor_block(block,chain);
            hdes_encrypt_block(ctx,block,out+off);
            memcpy(chain,out+off,8);
        }
        else
        {
            uint8_t block[8];
            hdes_decrypt_block(ctx,in+off,block);
            hdes_xor_block(block,chain);
            memcpy(out+off,block,8);
            memcpy(chain,in+off,8);
        }
    }
    return 0;
}

int hdes3_set_key_ede(const uint8_t key[HDES3_KEY_SIZE],hdes3_key_t *ctx)
{
    if((key==NULL) || (ctx==NULL)) return -1;
    if(hdes_set_key(key,&ctx->k1)!=0 || hdes_set_key(key+8,&ctx->k2)!=0 || hdes_set_key(key+16,&ctx->k3)!=0) return -1;
    return 0;
}

void hdes3_encrypt_block(const hdes3_key_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    uint8_t t[8];
    hdes_encrypt_block(&ctx->k1,in,t);
    hdes_decrypt_block(&ctx->k2,t,t);
    hdes_encrypt_block(&ctx->k3,t,out);
}

void hdes3_decrypt_block(const hdes3_key_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    uint8_t t[8];
    hdes_decrypt_block(&ctx->k3,in,t);
    hdes_encrypt_block(&ctx->k2,t,t);
    hdes_decrypt_block(&ctx->k1,t,out);
}

void hdes3_cbc_encrypt(const hdes3_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    (void)hdes3_cbc_encrypt_ex(ctx,iv,in,out,length,enc);
}

int hdes3_cbc_encrypt_ex(const hdes3_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL) || (iv==NULL) || ((length%HDES_BLOCK_SIZE)!=0) || ((length>0) && ((in==NULL) || (out==NULL))))
    {
        return -1;
    }
    uint8_t chain[8];
    memcpy(chain,iv,8);
    for(size_t off=0; off<length; off+=8)
    {
        if(enc)
        {
            uint8_t block[8];
            memcpy(block,in+off,8);
            hdes_xor_block(block,chain);
            hdes3_encrypt_block(ctx,block,out+off);
            memcpy(chain,out+off,8);
        }
        else
        {
            uint8_t block[8];
            hdes3_decrypt_block(ctx,in+off,block);
            hdes_xor_block(block,chain);
            memcpy(out+off,block,8);
            memcpy(chain,in+off,8);
        }
    }
    return 0;
}
