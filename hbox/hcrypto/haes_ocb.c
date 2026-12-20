/***************************************************************
 * Name:      haes_ocb.c
 * Purpose:   实现AES-OCB接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "haes.h"
#include "hconstanttime.h"
#include "hsecurezero.h"

/*
 * AES-OCB（RFC 7253）
 */

static void haes_ocb_block_xor(uint8_t *out,const uint8_t *a,const uint8_t *b)
{
    for(size_t i=0; i<HAES_BLOCK_SIZE; i++)
    {
        out[i]=(uint8_t)(a[i]^b[i]);
    }
}

static void haes_ocb_double(const uint8_t in[HAES_BLOCK_SIZE],uint8_t out[HAES_BLOCK_SIZE])
{
    uint8_t carry=0;
    for(size_t i=HAES_BLOCK_SIZE; i>0; i--)
    {
        uint8_t next=(uint8_t)(in[i-1]>>7);
        out[i-1]=(uint8_t)((in[i-1]<<1)|carry);
        carry=next;
    }
    if(carry!=0)
    {
        out[HAES_BLOCK_SIZE-1]^=0x87;
    }
}

static void haes_ocb_block_lshift(const uint8_t *in,size_t shift,uint8_t *out)
{
    uint8_t carry=0;
    for(size_t i=HAES_BLOCK_SIZE; i>0; i--)
    {
        uint8_t next=(uint8_t)(in[i-1]>>(8-shift));
        out[i-1]=(uint8_t)((in[i-1]<<shift)|carry);
        carry=next;
    }
}

static size_t haes_ocb_ntz(size_t n)
{
    size_t count=0;
    while((n&1)==0)
    {
        n>>=1;
        count++;
    }
    return count;
}

static void haes_ocb_lookup_l(const haes_ocb_context_t *ctx,size_t index,uint8_t out[HAES_BLOCK_SIZE])
{
    memcpy(out,ctx->l_zero,HAES_BLOCK_SIZE);
    for(size_t i=0; i<index; i++)
    {
        uint8_t next[HAES_BLOCK_SIZE];
        haes_ocb_double(out,next);
        memcpy(out,next,HAES_BLOCK_SIZE);
    }
}

static void haes_ocb_set_nonce(const haes_ocb_context_t *ctx,const uint8_t *nonce,size_t nonce_length,size_t tag_length,uint8_t offset[HAES_BLOCK_SIZE])
{
    uint8_t nonce_block[HAES_BLOCK_SIZE]= {0};
    nonce_block[0]=(uint8_t)(((tag_length*8)%128)<<1);
    memcpy(nonce_block+HAES_BLOCK_SIZE-nonce_length,nonce,nonce_length);
    nonce_block[HAES_BLOCK_SIZE-1-nonce_length]|=1;

    uint8_t tmp[HAES_BLOCK_SIZE];
    memcpy(tmp,nonce_block,HAES_BLOCK_SIZE);
    tmp[HAES_BLOCK_SIZE-1]&=0xc0;
    uint8_t ktop[HAES_BLOCK_SIZE];
    haes_encrypt(tmp,ktop,&ctx->key);

    uint8_t stretch[HAES_BLOCK_SIZE+8];
    memcpy(stretch,ktop,HAES_BLOCK_SIZE);
    for(size_t i=0; i<8; i++)
    {
        stretch[HAES_BLOCK_SIZE+i]=(uint8_t)(ktop[i]^ktop[i+1]);
    }

    size_t bottom=nonce_block[HAES_BLOCK_SIZE-1]&0x3f;
    size_t shift=bottom%8;
    haes_ocb_block_lshift(stretch+(bottom/8),shift,offset);
    uint8_t mask=(uint8_t)(0xff<<(8-shift));
    offset[HAES_BLOCK_SIZE-1]|=(uint8_t)((stretch[(bottom/8)+HAES_BLOCK_SIZE]&mask)>>(8-shift));

    hsecure_zero(nonce_block,sizeof(nonce_block));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(ktop,sizeof(ktop));
    hsecure_zero(stretch,sizeof(stretch));
}

static void haes_ocb_hash_aad(const haes_ocb_context_t *ctx,const uint8_t *aad,size_t aad_length,uint8_t sum[HAES_BLOCK_SIZE])
{
    uint8_t offset[HAES_BLOCK_SIZE]= {0};
    size_t blocks=aad_length/HAES_BLOCK_SIZE;
    size_t index=0;
    for(size_t i=1; i<=blocks; i++)
    {
        uint8_t l[HAES_BLOCK_SIZE];
        haes_ocb_lookup_l(ctx,haes_ocb_ntz(i),l);
        haes_ocb_block_xor(offset,offset,l);
        uint8_t block[HAES_BLOCK_SIZE];
        for(size_t j=0; j<HAES_BLOCK_SIZE; j++)
        {
            block[j]=(uint8_t)(aad[index+j]^offset[j]);
        }
        haes_encrypt(block,block,&ctx->key);
        haes_ocb_block_xor(sum,sum,block);
        index+=HAES_BLOCK_SIZE;
        hsecure_zero(l,sizeof(l));
        hsecure_zero(block,sizeof(block));
    }
    size_t remainder=aad_length%HAES_BLOCK_SIZE;
    if(remainder>0)
    {
        haes_ocb_block_xor(offset,offset,ctx->l_star);
        uint8_t block[HAES_BLOCK_SIZE]= {0};
        memcpy(block,aad+index,remainder);
        block[remainder]=0x80;
        haes_ocb_block_xor(block,block,offset);
        haes_encrypt(block,block,&ctx->key);
        haes_ocb_block_xor(sum,sum,block);
        hsecure_zero(block,sizeof(block));
    }
    hsecure_zero(offset,sizeof(offset));
}

static bool haes_ocb_context_valid(const haes_ocb_context_t *ctx)
{
    return (ctx!=NULL) && ((ctx->bits==128) || (ctx->bits==192) || (ctx->bits==256));
}

bool haes_ocb_encrypt(const haes_ocb_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag,size_t tag_length)
{
    if(!haes_ocb_context_valid(ctx) || (nonce==NULL) || (tag==NULL) || (nonce_length==0) || (nonce_length>HAES_OCB_NONCE_SIZE_MAX) || (tag_length==0) || (tag_length>HAES_OCB_TAG_SIZE_MAX))
    {
        if((tag!=NULL) && (tag_length>0) && (tag_length<=HAES_OCB_TAG_SIZE_MAX))
        {
            hsecure_zero(tag,tag_length);
        }
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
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

    uint8_t offset0[HAES_BLOCK_SIZE];
    haes_ocb_set_nonce(ctx,nonce,nonce_length,tag_length,offset0);

    uint8_t sum[HAES_BLOCK_SIZE]= {0};
    haes_ocb_hash_aad(ctx,aad,aad_length,sum);

    uint8_t offset[HAES_BLOCK_SIZE];
    memcpy(offset,offset0,HAES_BLOCK_SIZE);
    uint8_t checksum[HAES_BLOCK_SIZE]= {0};
    size_t blocks=length/HAES_BLOCK_SIZE;
    size_t index=0;
    for(size_t i=1; i<=blocks; i++)
    {
        uint8_t l[HAES_BLOCK_SIZE];
        haes_ocb_lookup_l(ctx,haes_ocb_ntz(i),l);
        haes_ocb_block_xor(offset,offset,l);
        uint8_t block[HAES_BLOCK_SIZE];
        for(size_t j=0; j<HAES_BLOCK_SIZE; j++)
        {
            block[j]=(uint8_t)(in[index+j]^offset[j]);
        }
        haes_ocb_block_xor(checksum,checksum,in+index);
        haes_encrypt(block,block,&ctx->key);
        haes_ocb_block_xor(block,block,offset);
        memcpy(out+index,block,HAES_BLOCK_SIZE);
        index+=HAES_BLOCK_SIZE;
        hsecure_zero(l,sizeof(l));
        hsecure_zero(block,sizeof(block));
    }
    size_t remainder=length%HAES_BLOCK_SIZE;
    if(remainder>0)
    {
        haes_ocb_block_xor(offset,offset,ctx->l_star);
        uint8_t pad[HAES_BLOCK_SIZE];
        haes_encrypt(offset,pad,&ctx->key);
        for(size_t i=0; i<remainder; i++)
        {
            out[index+i]=(uint8_t)(in[index+i]^pad[i]);
        }
        uint8_t last[HAES_BLOCK_SIZE]= {0};
        memcpy(last,in+index,remainder);
        last[remainder]=0x80;
        haes_ocb_block_xor(checksum,checksum,last);
        hsecure_zero(pad,sizeof(pad));
        hsecure_zero(last,sizeof(last));
    }

    uint8_t tag_block[HAES_BLOCK_SIZE];
    haes_ocb_block_xor(tag_block,checksum,offset);
    haes_ocb_block_xor(tag_block,tag_block,ctx->l_dollar);
    haes_encrypt(tag_block,tag_block,&ctx->key);
    haes_ocb_block_xor(tag_block,tag_block,sum);
    memcpy(tag,tag_block,tag_length);

    hsecure_zero(offset0,sizeof(offset0));
    hsecure_zero(sum,sizeof(sum));
    hsecure_zero(offset,sizeof(offset));
    hsecure_zero(checksum,sizeof(checksum));
    hsecure_zero(tag_block,sizeof(tag_block));
    return true;
}

bool haes_ocb_decrypt(const haes_ocb_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,size_t tag_length,uint8_t *out)
{
    if(!haes_ocb_context_valid(ctx) || (nonce==NULL) || (tag==NULL) || (nonce_length==0) || (nonce_length>HAES_OCB_NONCE_SIZE_MAX) || (tag_length==0) || (tag_length>HAES_OCB_TAG_SIZE_MAX))
    {
        if((out!=NULL) && (length>0))
        {
            memset(out,0,length);
        }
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

    uint8_t offset0[HAES_BLOCK_SIZE];
    haes_ocb_set_nonce(ctx,nonce,nonce_length,tag_length,offset0);

    uint8_t sum[HAES_BLOCK_SIZE]= {0};
    haes_ocb_hash_aad(ctx,aad,aad_length,sum);

    uint8_t offset[HAES_BLOCK_SIZE];
    memcpy(offset,offset0,HAES_BLOCK_SIZE);
    uint8_t checksum[HAES_BLOCK_SIZE]= {0};
    size_t blocks=length/HAES_BLOCK_SIZE;
    size_t index=0;
    for(size_t i=1; i<=blocks; i++)
    {
        uint8_t l[HAES_BLOCK_SIZE];
        haes_ocb_lookup_l(ctx,haes_ocb_ntz(i),l);
        haes_ocb_block_xor(offset,offset,l);
        uint8_t block[HAES_BLOCK_SIZE];
        for(size_t j=0; j<HAES_BLOCK_SIZE; j++)
        {
            block[j]=(uint8_t)(in[index+j]^offset[j]);
        }
        haes_decrypt(block,block,&ctx->dec_key);
        haes_ocb_block_xor(block,block,offset);
        memcpy(out+index,block,HAES_BLOCK_SIZE);
        haes_ocb_block_xor(checksum,checksum,block);
        index+=HAES_BLOCK_SIZE;
        hsecure_zero(l,sizeof(l));
        hsecure_zero(block,sizeof(block));
    }
    size_t remainder=length%HAES_BLOCK_SIZE;
    if(remainder>0)
    {
        haes_ocb_block_xor(offset,offset,ctx->l_star);
        uint8_t pad[HAES_BLOCK_SIZE];
        haes_encrypt(offset,pad,&ctx->key);
        for(size_t i=0; i<remainder; i++)
        {
            out[index+i]=(uint8_t)(in[index+i]^pad[i]);
        }
        uint8_t last[HAES_BLOCK_SIZE]= {0};
        memcpy(last,out+index,remainder);
        last[remainder]=0x80;
        haes_ocb_block_xor(checksum,checksum,last);
        hsecure_zero(pad,sizeof(pad));
        hsecure_zero(last,sizeof(last));
    }

    uint8_t tag_block[HAES_BLOCK_SIZE];
    haes_ocb_block_xor(tag_block,checksum,offset);
    haes_ocb_block_xor(tag_block,tag_block,ctx->l_dollar);
    haes_encrypt(tag_block,tag_block,&ctx->key);
    haes_ocb_block_xor(tag_block,tag_block,sum);
    bool ok=(hconstant_time_memcmp(tag_block,tag,tag_length)==0);
    if(!ok && (length>0))
    {
        memset(out,0,length);
    }

    hsecure_zero(offset0,sizeof(offset0));
    hsecure_zero(sum,sizeof(sum));
    hsecure_zero(offset,sizeof(offset));
    hsecure_zero(checksum,sizeof(checksum));
    hsecure_zero(tag_block,sizeof(tag_block));
    return ok;
}

int haes_ocb_set_key(haes_ocb_context_t *ctx,const uint8_t *userKey,const int bits)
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
    if(result==0)
    {
        result=haes_set_decrypt_key(userKey,bits,&ctx->dec_key);
    }
    if(result!=0)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return result;
    }
    uint8_t zero[HAES_BLOCK_SIZE]= {0};
    haes_encrypt(zero,ctx->l_star,&ctx->key);
    haes_ocb_double(ctx->l_star,ctx->l_dollar);
    haes_ocb_double(ctx->l_dollar,ctx->l_zero);
    ctx->bits=bits;
    hsecure_zero(zero,sizeof(zero));
    return 0;
}
