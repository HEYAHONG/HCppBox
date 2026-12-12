/***************************************************************
 * Name:      haead.c
 * Purpose:   实现分组密码AEAD/XTS共享核心
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "haead.h"
#include "string.h"
#include "hconstanttime.h"
#include "hsecurezero.h"

/*
 * GF(2^128)乘法（GCM规范）
 */
void haead_gf_mul(uint8_t x[HAEAD_BLOCK_SIZE],const uint8_t h[HAEAD_BLOCK_SIZE])
{
    uint8_t z[HAEAD_BLOCK_SIZE]= {0};
    uint8_t v[HAEAD_BLOCK_SIZE];
    memcpy(v,h,sizeof(v));
    for(size_t i=0; i<128; i++)
    {
        if((x[i/8] & (uint8_t)(0x80>>(i%8)))!=0)
        {
            for(size_t j=0; j<HAEAD_BLOCK_SIZE; j++)
            {
                z[j]^=v[j];
            }
        }
        uint8_t lsb=(uint8_t)(v[HAEAD_BLOCK_SIZE-1]&0x01);
        for(size_t j=HAEAD_BLOCK_SIZE-1; j>0; j--)
        {
            v[j]=(uint8_t)((v[j]>>1)|((v[j-1]&0x01)<<7));
        }
        v[0]>>=1;
        if(lsb)
        {
            v[0]^=0xE1;
        }
    }
    memcpy(x,z,sizeof(z));
    hsecure_zero(z,sizeof(z));
    hsecure_zero(v,sizeof(v));
}

static void haead_ghash_block(uint8_t *y,const uint8_t *h,const uint8_t *block)
{
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        y[i]^=block[i];
    }
    haead_gf_mul(y,h);
}

void haead_ghash_update(uint8_t y[HAEAD_BLOCK_SIZE],const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *data,size_t length)
{
    if((y==NULL) || (h==NULL) || ((data==NULL) && (length>0)))
    {
        return;
    }
    while(length>=HAEAD_BLOCK_SIZE)
    {
        haead_ghash_block(y,h,data);
        data+=HAEAD_BLOCK_SIZE;
        length-=HAEAD_BLOCK_SIZE;
    }
    if(length>0)
    {
        uint8_t block[HAEAD_BLOCK_SIZE]= {0};
        memcpy(block,data,length);
        haead_ghash_block(y,h,block);
        hsecure_zero(block,sizeof(block));
    }
}

void haead_ghash_length_block(uint8_t block[HAEAD_BLOCK_SIZE],uint64_t aad_bits,uint64_t text_bits)
{
    memset(block,0,HAEAD_BLOCK_SIZE);
    for(size_t i=0; i<8; i++)
    {
        block[7-i]=(uint8_t)(aad_bits>>(i*8));
        block[15-i]=(uint8_t)(text_bits>>(i*8));
    }
}

/*
 * 大端128位右移一位并按GCM规范约简
 */
static void haead_ghash_mulx_be(uint8_t block[HAEAD_BLOCK_SIZE])
{
    uint8_t lsb=(uint8_t)(block[HAEAD_BLOCK_SIZE-1]&0x01);
    for(size_t i=HAEAD_BLOCK_SIZE-1; i>0; i--)
    {
        block[i]=(uint8_t)((block[i]>>1)|((block[i-1]&0x01)<<7));
    }
    block[0]>>=1;
    if(lsb!=0)
    {
        block[0]^=0xE1;
    }
}

void haead_polyval_init(uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t auth_key[HAEAD_BLOCK_SIZE])
{
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        h[i]=auth_key[HAEAD_BLOCK_SIZE-1-i];
    }
    haead_ghash_mulx_be(h);
}

void haead_polyval_update(uint8_t y[HAEAD_BLOCK_SIZE],const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *data,size_t length)
{
    if((y==NULL) || (h==NULL) || ((data==NULL) && (length>0)))
    {
        return;
    }
    uint8_t state[HAEAD_BLOCK_SIZE];
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        state[i]=y[HAEAD_BLOCK_SIZE-1-i];
    }
    while(length>=HAEAD_BLOCK_SIZE)
    {
        uint8_t block[HAEAD_BLOCK_SIZE];
        for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
        {
            block[i]=data[HAEAD_BLOCK_SIZE-1-i];
        }
        haead_ghash_block(state,h,block);
        data+=HAEAD_BLOCK_SIZE;
        length-=HAEAD_BLOCK_SIZE;
    }
    if(length>0)
    {
        uint8_t block[HAEAD_BLOCK_SIZE]= {0};
        for(size_t i=0; i<length; i++)
        {
            block[HAEAD_BLOCK_SIZE-1-i]=data[i];
        }
        haead_ghash_block(state,h,block);
        hsecure_zero(block,sizeof(block));
    }
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        y[i]=state[HAEAD_BLOCK_SIZE-1-i];
    }
    hsecure_zero(state,sizeof(state));
}

/*
 * CMAC
 */
void haead_block_double(uint8_t block[HAEAD_BLOCK_SIZE])
{
    uint8_t carry=0;
    for(size_t i=HAEAD_BLOCK_SIZE; i>0; i--)
    {
        uint8_t next=(uint8_t)(block[i-1]>>7);
        block[i-1]=(uint8_t)((block[i-1]<<1)|carry);
        carry=next;
    }
    if(carry!=0)
    {
        block[HAEAD_BLOCK_SIZE-1]^=0x87;
    }
}

void haead_cmac_init(haead_cmac_context_t *cmac,haead_block_encrypt_t encrypt,const void *ctx)
{
    if((cmac==NULL) || (encrypt==NULL))
    {
        return;
    }
    memset(cmac,0,sizeof(*cmac));
    cmac->encrypt=encrypt;
    cmac->ctx=ctx;
    uint8_t zero[HAEAD_BLOCK_SIZE]= {0};
    if(!encrypt(ctx,zero,cmac->state))
    {
        memset(cmac,0,sizeof(*cmac));
        return;
    }
    memcpy(cmac->k1,cmac->state,HAEAD_BLOCK_SIZE);
    haead_block_double(cmac->k1);
    memcpy(cmac->k2,cmac->k1,HAEAD_BLOCK_SIZE);
    haead_block_double(cmac->k2);
    memset(cmac->state,0,sizeof(cmac->state));
}

void haead_cmac_update(haead_cmac_context_t *cmac,const uint8_t *data,size_t length)
{
    if((cmac==NULL) || ((data==NULL) && (length>0)))
    {
        return;
    }
    while(length>0)
    {
        if(cmac->used==HAEAD_BLOCK_SIZE)
        {
            uint8_t input[HAEAD_BLOCK_SIZE];
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                input[i]=(uint8_t)(cmac->state[i]^cmac->buffer[i]);
            }
            if(!cmac->encrypt(cmac->ctx,input,cmac->state))
            {
                hsecure_zero(input,sizeof(input));
                return;
            }
            hsecure_zero(input,sizeof(input));
            cmac->used=0;
        }
        cmac->buffer[cmac->used]=*data;
        cmac->used++;
        data++;
        length--;
    }
}

void haead_cmac_final(haead_cmac_context_t *cmac,uint8_t mac[HAEAD_BLOCK_SIZE])
{
    if((cmac==NULL) || (mac==NULL) || (cmac->encrypt==NULL))
    {
        return;
    }
    uint8_t block[HAEAD_BLOCK_SIZE]= {0};
    const uint8_t *subkey=cmac->k2;
    if(cmac->used==HAEAD_BLOCK_SIZE)
    {
        memcpy(block,cmac->buffer,HAEAD_BLOCK_SIZE);
        subkey=cmac->k1;
    }
    else
    {
        memcpy(block,cmac->buffer,cmac->used);
        block[cmac->used]=0x80;
    }
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        block[i]^=subkey[i];
        block[i]^=cmac->state[i];
    }
    (void)cmac->encrypt(cmac->ctx,block,mac);
    hsecure_zero(block,sizeof(block));
    memset(cmac->buffer,0,sizeof(cmac->buffer));
    memset(cmac->state,0,sizeof(cmac->state));
    cmac->used=0;
}

void haead_cmac(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t *data,size_t length,uint8_t mac[HAEAD_BLOCK_SIZE])
{
    haead_cmac_context_t cmac;
    haead_cmac_init(&cmac,encrypt,ctx);
    haead_cmac_update(&cmac,data,length);
    haead_cmac_final(&cmac,mac);
    hsecure_zero(&cmac,sizeof(cmac));
}

/*
 * GCM
 */
static void haead_gcm_put64(uint8_t *out,uint64_t value)
{
    for(size_t i=0; i<8; i++)
    {
        out[7-i]=(uint8_t)(value>>(i*8));
    }
}

static void haead_gcm_inc32(uint8_t *counter)
{
    for(size_t i=HAEAD_BLOCK_SIZE; i>12; i--)
    {
        counter[i-1]++;
        if(counter[i-1]!=0)
        {
            break;
        }
    }
}

static void haead_gcm_compute_j0(const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *iv,size_t iv_length,uint8_t *j0)
{
    if(iv_length==12)
    {
        memcpy(j0,iv,12);
        j0[12]=0;
        j0[13]=0;
        j0[14]=0;
        j0[15]=1;
        return;
    }
    uint8_t y[HAEAD_BLOCK_SIZE]= {0};
    haead_ghash_update(y,h,iv,iv_length);
    uint8_t length_block[HAEAD_BLOCK_SIZE]= {0};
    haead_gcm_put64(length_block+8,(uint64_t)iv_length*8);
    haead_ghash_block(y,h,length_block);
    memcpy(j0,y,sizeof(y));
    hsecure_zero(y,sizeof(y));
    hsecure_zero(length_block,sizeof(length_block));
}

static bool haead_gcm_ctr32(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t *j0,const uint8_t *in,uint8_t *out,size_t length)
{
    bool ok=true;
    uint8_t counter[HAEAD_BLOCK_SIZE];
    memcpy(counter,j0,sizeof(counter));
    uint8_t keystream[HAEAD_BLOCK_SIZE];
    size_t offset=0;
    while(offset<length)
    {
        haead_gcm_inc32(counter);
        if(!encrypt(ctx,counter,keystream))
        {
            ok=false;
            break;
        }
        size_t block_length=length-offset;
        if(block_length>HAEAD_BLOCK_SIZE)
        {
            block_length=HAEAD_BLOCK_SIZE;
        }
        for(size_t i=0; i<block_length; i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^keystream[i]);
        }
        offset+=block_length;
    }
    hsecure_zero(counter,sizeof(counter));
    hsecure_zero(keystream,sizeof(keystream));
    return ok;
}

static bool haead_gcm_compute_tag(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *j0,const uint8_t *aad,size_t aad_length,const uint8_t *ciphertext,size_t length,uint8_t tag[HAEAD_BLOCK_SIZE])
{
    uint8_t tag_mask[HAEAD_BLOCK_SIZE];
    if(!encrypt(ctx,j0,tag_mask))
    {
        memset(tag,0,HAEAD_BLOCK_SIZE);
        return false;
    }
    uint8_t y[HAEAD_BLOCK_SIZE]= {0};
    haead_ghash_update(y,h,aad,aad_length);
    haead_ghash_update(y,h,ciphertext,length);
    uint8_t length_block[HAEAD_BLOCK_SIZE]= {0};
    haead_ghash_length_block(length_block,(uint64_t)aad_length*8,(uint64_t)length*8);
    haead_ghash_block(y,h,length_block);
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        tag[i]=(uint8_t)(y[i]^tag_mask[i]);
    }
    hsecure_zero(tag_mask,sizeof(tag_mask));
    hsecure_zero(y,sizeof(y));
    hsecure_zero(length_block,sizeof(length_block));
    return true;
}

bool haead_gcm_encrypt(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAEAD_BLOCK_SIZE])
{
    if((encrypt==NULL) || (ctx==NULL) || (h==NULL) || (iv==NULL) || (iv_length==0) || (tag==NULL))
    {
        return false;
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        return false;
    }
    if((aad_length>0) && (aad==NULL))
    {
        return false;
    }
    uint8_t j0[HAEAD_BLOCK_SIZE];
    haead_gcm_compute_j0(h,iv,iv_length,j0);
    bool ok=haead_gcm_ctr32(encrypt,ctx,j0,in,out,length);
    ok=ok && haead_gcm_compute_tag(encrypt,ctx,h,j0,aad,aad_length,out,length,tag);
    hsecure_zero(j0,sizeof(j0));
    return ok;
}

bool haead_gcm_decrypt(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HAEAD_BLOCK_SIZE],uint8_t *out)
{
    if((encrypt==NULL) || (ctx==NULL) || (h==NULL) || (iv==NULL) || (iv_length==0) || (tag==NULL))
    {
        return false;
    }
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        return false;
    }
    if((aad_length>0) && (aad==NULL))
    {
        return false;
    }
    uint8_t j0[HAEAD_BLOCK_SIZE];
    haead_gcm_compute_j0(h,iv,iv_length,j0);
    uint8_t computed_tag[HAEAD_BLOCK_SIZE];
    bool ok=haead_gcm_compute_tag(encrypt,ctx,h,j0,aad,aad_length,in,length,computed_tag);
    ok=ok && (hconstant_time_memcmp(computed_tag,tag,HAEAD_BLOCK_SIZE)==0);
    if(ok)
    {
        ok=haead_gcm_ctr32(encrypt,ctx,j0,in,out,length);
    }
    else if(length>0)
    {
        memset(out,0,length);
    }
    hsecure_zero(j0,sizeof(j0));
    hsecure_zero(computed_tag,sizeof(computed_tag));
    return ok;
}

/*
 * CCM
 */
static void haead_ccm_xor_block(uint8_t *dst,const uint8_t *a,const uint8_t *b)
{
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        dst[i]=a[i]^b[i];
    }
}

static void haead_ccm_mac_block(haead_block_encrypt_t encrypt,const void *ctx,uint8_t state[HAEAD_BLOCK_SIZE],const uint8_t block[HAEAD_BLOCK_SIZE])
{
    uint8_t input[HAEAD_BLOCK_SIZE];
    haead_ccm_xor_block(input,state,block);
    if(!encrypt(ctx,input,state))
    {
        memset(state,0,HAEAD_BLOCK_SIZE);
    }
    hsecure_zero(input,sizeof(input));
}

static void haead_ccm_mac_bytes(haead_block_encrypt_t encrypt,const void *ctx,uint8_t state[HAEAD_BLOCK_SIZE],uint8_t partial[HAEAD_BLOCK_SIZE],size_t *used,const uint8_t *data,size_t length)
{
    while(length>0)
    {
        partial[*used]=*data;
        (*used)++;
        data++;
        length--;
        if(*used==HAEAD_BLOCK_SIZE)
        {
            haead_ccm_mac_block(encrypt,ctx,state,partial);
            *used=0;
        }
    }
}

static void haead_ccm_mac_flush(haead_block_encrypt_t encrypt,const void *ctx,uint8_t state[HAEAD_BLOCK_SIZE],uint8_t partial[HAEAD_BLOCK_SIZE],size_t *used)
{
    if(*used>0)
    {
        memset(partial+*used,0,HAEAD_BLOCK_SIZE-*used);
        haead_ccm_mac_block(encrypt,ctx,state,partial);
        *used=0;
    }
}

static void haead_ccm_ctr_crypt(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t *nonce,size_t nonce_length,size_t counter,uint8_t *data,size_t length)
{
    size_t l=15-nonce_length;
    uint8_t a[HAEAD_BLOCK_SIZE];
    uint8_t s[HAEAD_BLOCK_SIZE];
    while(length>0)
    {
        memset(a,0,sizeof(a));
        a[0]=(uint8_t)(l-1);
        memcpy(a+1,nonce,nonce_length);
        for(size_t i=0; i<l; i++)
        {
            a[HAEAD_BLOCK_SIZE-1-i]=(uint8_t)((uint64_t)counter>>(8*i));
        }
        if(!encrypt(ctx,a,s))
        {
            memset(s,0,sizeof(s));
        }
        size_t count=length>HAEAD_BLOCK_SIZE?HAEAD_BLOCK_SIZE:length;
        for(size_t i=0; i<count; i++)
        {
            data[i]^=s[i];
        }
        data+=count;
        length-=count;
        counter++;
    }
    hsecure_zero(a,sizeof(a));
    hsecure_zero(s,sizeof(s));
}

static bool haead_ccm_core(haead_block_encrypt_t encrypt,const void *ctx,size_t tag_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,const uint8_t *tag,bool encrypt_mode)
{
    if((encrypt==NULL) || (ctx==NULL) || (nonce==NULL) || (tag==NULL))
    {
        return false;
    }
    if((tag_length < 4) || (tag_length > 16) || ((tag_length%2)!=0))
    {
        return false;
    }
    if((nonce_length<7) || (nonce_length>13))
    {
        return false;
    }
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
    if((length>0) && ((in==NULL) || (out==NULL)))
    {
        return false;
    }
    size_t l=15-nonce_length;
    if((l<sizeof(size_t)) && (length >= ((size_t)1<<(8*l))))
    {
        return false;
    }
    uint8_t state[HAEAD_BLOCK_SIZE];
    uint8_t partial[HAEAD_BLOCK_SIZE];
    uint8_t b0[HAEAD_BLOCK_SIZE];
    size_t used=0;
    const uint8_t *plaintext=in;
    if(!encrypt_mode)
    {
        if(length>0)
        {
            memcpy(out,in,length);
            haead_ccm_ctr_crypt(encrypt,ctx,nonce,nonce_length,1,out,length);
        }
        plaintext=out;
    }
    memset(state,0,sizeof(state));
    memset(partial,0,sizeof(partial));
    memset(b0,0,sizeof(b0));
    b0[0]=(uint8_t)(((aad_length>0)?0x40:0)|(((tag_length-2)/2)<<3)|(l-1));
    memcpy(b0+1,nonce,nonce_length);
    for(size_t i=0; i<l; i++)
    {
        b0[HAEAD_BLOCK_SIZE-1-i]=(uint8_t)((uint64_t)length>>(8*i));
    }
    haead_ccm_mac_bytes(encrypt,ctx,state,partial,&used,b0,sizeof(b0));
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
        haead_ccm_mac_bytes(encrypt,ctx,state,partial,&used,length_bytes,length_bytes_length);
        haead_ccm_mac_bytes(encrypt,ctx,state,partial,&used,aad,aad_length);
        haead_ccm_mac_flush(encrypt,ctx,state,partial,&used);
    }
    if(length>0)
    {
        haead_ccm_mac_bytes(encrypt,ctx,state,partial,&used,plaintext,length);
        haead_ccm_mac_flush(encrypt,ctx,state,partial,&used);
    }
    uint8_t s0[HAEAD_BLOCK_SIZE];
    memset(b0,0,sizeof(b0));
    b0[0]=(uint8_t)(l-1);
    memcpy(b0+1,nonce,nonce_length);
    if(!encrypt(ctx,b0,s0))
    {
        memset(s0,0,sizeof(s0));
    }
    uint8_t computed[16];
    for(size_t i=0; i<tag_length; i++)
    {
        computed[i]=(uint8_t)(state[i]^s0[i]);
    }
    bool ok=true;
    if(encrypt_mode)
    {
        memcpy((uint8_t *)tag,computed,tag_length);
        if(length>0)
        {
            memcpy(out,in,length);
            haead_ccm_ctr_crypt(encrypt,ctx,nonce,nonce_length,1,out,length);
        }
    }
    else
    {
        ok=(hconstant_time_memcmp(computed,tag,tag_length)==0);
        if(!ok && (length>0))
        {
            memset(out,0,length);
        }
    }
    hsecure_zero(state,sizeof(state));
    hsecure_zero(partial,sizeof(partial));
    hsecure_zero(b0,sizeof(b0));
    hsecure_zero(s0,sizeof(s0));
    hsecure_zero(computed,sizeof(computed));
    return ok;
}

bool haead_ccm_encrypt(haead_block_encrypt_t encrypt,const void *ctx,size_t tag_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag)
{
    return haead_ccm_core(encrypt,ctx,tag_length,nonce,nonce_length,aad,aad_length,in,length,out,tag,true);
}

bool haead_ccm_decrypt(haead_block_encrypt_t encrypt,const void *ctx,size_t tag_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out)
{
    return haead_ccm_core(encrypt,ctx,tag_length,nonce,nonce_length,aad,aad_length,in,length,out,tag,false);
}

/*
 * XTS
 */
static void haead_xts_tweak_mul_x(uint8_t *tweak)
{
    uint8_t carry=0;
    for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
    {
        uint8_t next=(uint8_t)(tweak[i]>>7);
        tweak[i]=(uint8_t)((tweak[i]<<1)|carry);
        carry=next;
    }
    if(carry!=0)
    {
        tweak[0]^=0x87;
    }
}

static bool haead_xts_crypt(haead_block_crypt_t crypt,const void *data_ctx,haead_block_encrypt_t tweak_encrypt,const void *tweak_ctx,const uint8_t *in,uint8_t *out,const size_t length,const uint8_t tweak[HAEAD_BLOCK_SIZE],bool enc)
{
    if((crypt==NULL) || (data_ctx==NULL) || (tweak_encrypt==NULL) || (tweak_ctx==NULL) || (in==NULL) || (out==NULL) || (tweak==NULL) || (length<HAEAD_BLOCK_SIZE))
    {
        return false;
    }

    uint8_t current_tweak[HAEAD_BLOCK_SIZE];
    memcpy(current_tweak,tweak,HAEAD_BLOCK_SIZE);
    if(!tweak_encrypt(tweak_ctx,current_tweak,current_tweak))
    {
        return false;
    }

    const size_t full_blocks=length/HAEAD_BLOCK_SIZE;
    const size_t remainder=length%HAEAD_BLOCK_SIZE;
    size_t normal_blocks=full_blocks;
    if(remainder!=0)
    {
        normal_blocks=full_blocks-1;
    }

    size_t offset=0;
    for(size_t i=0; i<normal_blocks; i++)
    {
        uint8_t block[HAEAD_BLOCK_SIZE];
        for(size_t j=0; j<HAEAD_BLOCK_SIZE; j++)
        {
            block[j]=(uint8_t)(in[offset+j]^current_tweak[j]);
        }
        if(!crypt(data_ctx,block,block,enc))
        {
            hsecure_zero(block,sizeof(block));
            return false;
        }
        for(size_t j=0; j<HAEAD_BLOCK_SIZE; j++)
        {
            out[offset+j]=(uint8_t)(block[j]^current_tweak[j]);
        }
        hsecure_zero(block,sizeof(block));
        offset+=HAEAD_BLOCK_SIZE;
        haead_xts_tweak_mul_x(current_tweak);
    }

    if(remainder!=0)
    {
        uint8_t partial[HAEAD_BLOCK_SIZE];
        uint8_t block[HAEAD_BLOCK_SIZE];
        uint8_t next_tweak[HAEAD_BLOCK_SIZE];

        memcpy(partial,in+offset+HAEAD_BLOCK_SIZE,remainder);
        memset(partial+remainder,0,HAEAD_BLOCK_SIZE-remainder);
        memcpy(next_tweak,current_tweak,HAEAD_BLOCK_SIZE);
        haead_xts_tweak_mul_x(next_tweak);

        if(enc)
        {
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]=(uint8_t)(in[offset+i]^current_tweak[i]);
            }
            if(!crypt(data_ctx,block,block,true))
            {
                hsecure_zero(partial,sizeof(partial));
                hsecure_zero(block,sizeof(block));
                hsecure_zero(next_tweak,sizeof(next_tweak));
                return false;
            }
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]^=current_tweak[i];
            }
            memcpy(out+offset+HAEAD_BLOCK_SIZE,block,remainder);
            memcpy(block,partial,remainder);
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]^=next_tweak[i];
            }
            if(!crypt(data_ctx,block,block,true))
            {
                hsecure_zero(partial,sizeof(partial));
                hsecure_zero(block,sizeof(block));
                hsecure_zero(next_tweak,sizeof(next_tweak));
                return false;
            }
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]^=next_tweak[i];
            }
            memcpy(out+offset,block,HAEAD_BLOCK_SIZE);
        }
        else
        {
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]=(uint8_t)(in[offset+i]^next_tweak[i]);
            }
            if(!crypt(data_ctx,block,block,false))
            {
                hsecure_zero(partial,sizeof(partial));
                hsecure_zero(block,sizeof(block));
                hsecure_zero(next_tweak,sizeof(next_tweak));
                return false;
            }
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]^=next_tweak[i];
            }
            memcpy(out+offset+HAEAD_BLOCK_SIZE,block,remainder);
            memcpy(block,partial,remainder);
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]^=current_tweak[i];
            }
            if(!crypt(data_ctx,block,block,false))
            {
                hsecure_zero(partial,sizeof(partial));
                hsecure_zero(block,sizeof(block));
                hsecure_zero(next_tweak,sizeof(next_tweak));
                return false;
            }
            for(size_t i=0; i<HAEAD_BLOCK_SIZE; i++)
            {
                block[i]^=current_tweak[i];
            }
            memcpy(out+offset,block,HAEAD_BLOCK_SIZE);
        }

        hsecure_zero(partial,sizeof(partial));
        hsecure_zero(block,sizeof(block));
        hsecure_zero(next_tweak,sizeof(next_tweak));
    }

    hsecure_zero(current_tweak,sizeof(current_tweak));
    return true;
}

bool haead_xts_encrypt(haead_block_crypt_t crypt,const void *data_ctx,haead_block_encrypt_t tweak_encrypt,const void *tweak_ctx,const uint8_t *in,uint8_t *out,size_t length,const uint8_t tweak[HAEAD_BLOCK_SIZE])
{
    return haead_xts_crypt(crypt,data_ctx,tweak_encrypt,tweak_ctx,in,out,length,tweak,true);
}

bool haead_xts_decrypt(haead_block_crypt_t crypt,const void *data_ctx,haead_block_encrypt_t tweak_encrypt,const void *tweak_ctx,const uint8_t *in,uint8_t *out,size_t length,const uint8_t tweak[HAEAD_BLOCK_SIZE])
{
    return haead_xts_crypt(crypt,data_ctx,tweak_encrypt,tweak_ctx,in,out,length,tweak,false);
}
