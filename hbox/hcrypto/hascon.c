/***************************************************************
 * Name:      hascon.c
 * Purpose:   实现hascon接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* ASCON-AEAD128（NIST SP 800-232）一次性加解密实现。 */
#include "hascon.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include "string.h"

#define HASCON_STATE_WORDS      5
#define HASCON_RATE_BYTES       16
#define HASCON_DOMAIN_SEPARATOR 0x8000000000000000ULL
#define HASCON_IV               0x00001000808C0001ULL

static uint64_t hascon_load64_le(const uint8_t *data)
{
    uint64_t value=0;
    for(size_t i=0; i<8; i++)
    {
        value|=(uint64_t)data[i]<<(8*i);
    }
    return value;
}

static void hascon_store64_le(uint8_t *data,uint64_t value)
{
    for(size_t i=0; i<8; i++)
    {
        data[i]=(uint8_t)(value>>(8*i));
    }
}

static uint64_t hascon_ror64(uint64_t value,unsigned int shift)
{
    return (value<<(64-shift))|(value>>shift);
}

static void hascon_round(uint64_t state[HASCON_STATE_WORDS],uint64_t constant)
{
    uint64_t q0;
    uint64_t q1;

    state[2]^=constant;

    state[0]^=state[4];
    state[4]^=state[3];
    state[2]^=state[1];
    q0=state[0]&(~state[4]);
    q1=state[2]&(~state[1]);
    state[0]^=q1;
    q1=state[4]&(~state[3]);
    state[2]^=q1;
    q1=state[1]&(~state[0]);
    state[4]^=q1;
    q1=state[3]&(~state[2]);
    state[1]^=q1;
    state[3]^=q0;
    state[1]^=state[0];
    state[3]^=state[2];
    state[0]^=state[4];
    state[2]=~state[2];

    state[0]^=hascon_ror64(state[0],19)^hascon_ror64(state[0],28);
    state[1]^=hascon_ror64(state[1],61)^hascon_ror64(state[1],39);
    state[2]^=hascon_ror64(state[2],1)^hascon_ror64(state[2],6);
    state[3]^=hascon_ror64(state[3],10)^hascon_ror64(state[3],17);
    state[4]^=hascon_ror64(state[4],7)^hascon_ror64(state[4],41);
}

static void hascon_p8(uint64_t state[HASCON_STATE_WORDS])
{
    static const uint64_t constants[8]=
    {
        0xB4ULL,0xA5ULL,0x96ULL,0x87ULL,0x78ULL,0x69ULL,0x5AULL,0x4BULL
    };
    for(size_t i=0; i<sizeof(constants)/sizeof(constants[0]); i++)
    {
        hascon_round(state,constants[i]);
    }
}

static void hascon_p12(uint64_t state[HASCON_STATE_WORDS])
{
    static const uint64_t constants[4]=
    {
        0xF0ULL,0xE1ULL,0xD2ULL,0xC3ULL
    };
    for(size_t i=0; i<sizeof(constants)/sizeof(constants[0]); i++)
    {
        hascon_round(state,constants[i]);
    }
    hascon_p8(state);
}

static uint8_t hascon_get_byte(const uint64_t state[HASCON_STATE_WORDS],size_t offset)
{
    return (uint8_t)(state[offset/8]>>(8*(offset%8)));
}

static void hascon_set_byte(uint64_t state[HASCON_STATE_WORDS],size_t offset,uint8_t value)
{
    size_t lane=offset/8;
    unsigned int shift=(unsigned int)(8*(offset%8));
    uint64_t mask=((uint64_t)0xFF)<<shift;
    state[lane]=(state[lane]&(~mask))|((uint64_t)value<<shift);
}

static void hascon_xor_byte(uint64_t state[HASCON_STATE_WORDS],size_t offset,uint8_t value)
{
    size_t lane=offset/8;
    unsigned int shift=(unsigned int)(8*(offset%8));
    state[lane]^=((uint64_t)value)<<shift;
}

static void hascon_absorb_ad(uint64_t state[HASCON_STATE_WORDS],const uint8_t *aad,size_t aad_length)
{
    if(aad_length==0)
    {
        return;
    }
    while(aad_length>=HASCON_RATE_BYTES)
    {
        state[0]^=hascon_load64_le(aad);
        state[1]^=hascon_load64_le(aad+8);
        hascon_p8(state);
        aad+=HASCON_RATE_BYTES;
        aad_length-=HASCON_RATE_BYTES;
    }
    uint8_t block[HASCON_RATE_BYTES]= {0};
    if(aad_length>0)
    {
        memcpy(block,aad,aad_length);
    }
    block[aad_length]=0x01;
    state[0]^=hascon_load64_le(block);
    state[1]^=hascon_load64_le(block+8);
    hascon_p8(state);
    hsecure_zero(block,sizeof(block));
}

static void hascon_initialize(uint64_t state[HASCON_STATE_WORDS],const hascon_aead128_context_t *ctx,const uint8_t nonce[HASCON_AEAD128_NONCE_SIZE])
{
    state[0]=HASCON_IV;
    state[1]=ctx->key[0];
    state[2]=ctx->key[1];
    state[3]=hascon_load64_le(nonce);
    state[4]=hascon_load64_le(nonce+8);
    hascon_p12(state);
    state[3]^=ctx->key[0];
    state[4]^=ctx->key[1];
}

static void hascon_finalize(const hascon_aead128_context_t *ctx,uint64_t state[HASCON_STATE_WORDS],uint8_t tag[HASCON_AEAD128_TAG_SIZE])
{
    state[2]^=ctx->key[0];
    state[3]^=ctx->key[1];
    hascon_p12(state);
    state[3]^=ctx->key[0];
    state[4]^=ctx->key[1];
    hascon_store64_le(tag,state[3]);
    hascon_store64_le(tag+8,state[4]);
}

int hascon_aead128_set_key(hascon_aead128_context_t *ctx,const uint8_t key[HASCON_AEAD128_KEY_SIZE])
{
    if((ctx==NULL) || (key==NULL))
    {
        return -1;
    }
    ctx->key[0]=hascon_load64_le(key);
    ctx->key[1]=hascon_load64_le(key+8);
    return 0;
}

bool hascon_aead128_encrypt(const hascon_aead128_context_t *ctx,const uint8_t nonce[HASCON_AEAD128_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HASCON_AEAD128_TAG_SIZE])
{
    if((ctx==NULL) || (nonce==NULL) || (tag==NULL))
    {
        return false;
    }
    if((aad_length>0) && (aad==NULL))
    {
        return false;
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        return false;
    }
    uint64_t state[HASCON_STATE_WORDS];
    hascon_initialize(state,ctx,nonce);
    hascon_absorb_ad(state,aad,aad_length);
    state[4]^=HASCON_DOMAIN_SEPARATOR;

    size_t offset=0;
    while((length-offset)>=HASCON_RATE_BYTES)
    {
        state[0]^=hascon_load64_le(in+offset);
        state[1]^=hascon_load64_le(in+offset+8);
        hascon_store64_le(out+offset,state[0]);
        hascon_store64_le(out+offset+8,state[1]);
        hascon_p8(state);
        offset+=HASCON_RATE_BYTES;
    }
    uint8_t block[HASCON_RATE_BYTES]= {0};
    size_t remainder=length-offset;
    if(remainder>0)
    {
        memcpy(block,in+offset,remainder);
    }
    block[remainder]=0x01;
    state[0]^=hascon_load64_le(block);
    state[1]^=hascon_load64_le(block+8);
    if(remainder>0)
    {
        uint8_t last[HASCON_RATE_BYTES];
        hascon_store64_le(last,state[0]);
        hascon_store64_le(last+8,state[1]);
        memcpy(out+offset,last,remainder);
        hsecure_zero(last,sizeof(last));
    }
    hsecure_zero(block,sizeof(block));
    hascon_finalize(ctx,state,tag);
    hsecure_zero(state,sizeof(state));
    return true;
}

bool hascon_aead128_decrypt(const hascon_aead128_context_t *ctx,const uint8_t nonce[HASCON_AEAD128_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HASCON_AEAD128_TAG_SIZE],uint8_t *out)
{
    if((ctx==NULL) || (nonce==NULL) || (tag==NULL))
    {
        return false;
    }
    if((aad_length>0) && (aad==NULL))
    {
        return false;
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        return false;
    }
    uint64_t state[HASCON_STATE_WORDS];
    hascon_initialize(state,ctx,nonce);
    hascon_absorb_ad(state,aad,aad_length);
    state[4]^=HASCON_DOMAIN_SEPARATOR;

    size_t offset=0;
    while((length-offset)>=HASCON_RATE_BYTES)
    {
        for(size_t i=0; i<HASCON_RATE_BYTES; i++)
        {
            uint8_t cipher=in[offset+i];
            out[offset+i]=(uint8_t)(hascon_get_byte(state,i)^cipher);
            hascon_set_byte(state,i,cipher);
        }
        hascon_p8(state);
        offset+=HASCON_RATE_BYTES;
    }
    size_t remainder=length-offset;
    for(size_t i=0; i<remainder; i++)
    {
        uint8_t cipher=in[offset+i];
        out[offset+i]=(uint8_t)(hascon_get_byte(state,i)^cipher);
        hascon_set_byte(state,i,cipher);
    }
    hascon_xor_byte(state,remainder,0x01);

    uint8_t computed[HASCON_AEAD128_TAG_SIZE];
    hascon_finalize(ctx,state,computed);
    hsecure_zero(state,sizeof(state));
    bool ok=(hconstant_time_memcmp(computed,tag,sizeof(computed))==0);
    hsecure_zero(computed,sizeof(computed));
    if(!ok && (length>0))
    {
        hsecure_zero(out,length);
    }
    return ok;
}
