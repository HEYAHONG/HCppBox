/***************************************************************
 * Name:      hpss.c
 * Purpose:   实现hpss接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpss.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../../hdefaults.h"
#include "../hsha.h"
#include "hrsa1024.h"
#include "hrsa2048.h"
#include "hrsa3072.h"
#include "hrsa4096.h"
#include "hrsa_dynamic.h"

size_t hpss_hash_length(hpss_hash_algorithm_t hash)
{
    switch(hash)
    {
    case HPSS_HASH_SHA1:
        return 20;
    case HPSS_HASH_SHA224:
        return 28;
    case HPSS_HASH_SHA256:
        return 32;
    case HPSS_HASH_SHA384:
        return 48;
    case HPSS_HASH_SHA512:
        return 64;
    default:
        break;
    }
    return 0;
}

static bool hpss_digest(hpss_hash_algorithm_t hash,const uint8_t *input,size_t length,uint8_t *output)
{
    switch(hash)
    {
    case HPSS_HASH_SHA1:
    {
        hsha1_sha_t value;
        if(hsha1_sha(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HPSS_HASH_SHA224:
    {
        hsha2_sha224_t value;
        if(hsha2_sha224(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HPSS_HASH_SHA256:
    {
        hsha2_sha256_t value;
        if(hsha2_sha256(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HPSS_HASH_SHA384:
    {
        hsha2_sha384_t value;
        if(hsha2_sha384(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HPSS_HASH_SHA512:
    {
        hsha2_sha512_t value;
        if(hsha2_sha512(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    default:
        break;
    }
    return false;
}

static bool hpss_mgf1(hpss_hash_algorithm_t hash,const uint8_t *seed,size_t seed_length,uint8_t *mask,size_t mask_length)
{
    uint8_t buffer[HPSS_MAX_HASH_BYTES+4];
    uint8_t digest[HPSS_MAX_HASH_BYTES];
    size_t hash_length=hpss_hash_length(hash);
    if((hash_length==0) || (seed_length>HPSS_MAX_HASH_BYTES) || (mask==NULL))
    {
        return false;
    }
    memcpy(buffer,seed,seed_length);
    size_t offset=0;
    uint32_t counter=0;
    while(offset<mask_length)
    {
        buffer[seed_length+0]=(uint8_t)(counter>>24);
        buffer[seed_length+1]=(uint8_t)(counter>>16);
        buffer[seed_length+2]=(uint8_t)(counter>>8);
        buffer[seed_length+3]=(uint8_t)(counter);
        if(!hpss_digest(hash,buffer,seed_length+4,digest))
        {
            return false;
        }
        size_t length=mask_length-offset;
        if(length>hash_length)
        {
            length=hash_length;
        }
        memcpy(&mask[offset],digest,length);
        offset+=length;
        counter++;
    }
    return true;
}

static bool hpss_emsa_pss_encode_core(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length)
{
    size_t hash_length=hpss_hash_length(hash);

    if((ctx==NULL) || (hash_length==0) || (mhash==NULL) || (mhash_length!=hash_length) || (em==NULL))
    {
        return false;
    }
    if((em_bits==0) || (em_bits>(SIZE_MAX-7)) || (em_length != ((em_bits+7)/8)))
    {
        return false;
    }
    if(em_length>HPSS_MAX_KEY_BYTES)
    {
        return false;
    }
    if((salt_length>HPSS_MAX_SALT_BYTES) || (salt_length>0 && salt==NULL))
    {
        return false;
    }
    if(em_length < hash_length+salt_length+2)
    {
        return false;
    }

    uint8_t mprime[8+HPSS_MAX_HASH_BYTES+HPSS_MAX_KEY_BYTES];
    memset(mprime,0,8);
    memcpy(&mprime[8],mhash,hash_length);
    if(salt_length>0)
    {
        memcpy(&mprime[8+hash_length],salt,salt_length);
    }
    if(!hpss_digest(hash,mprime,8+hash_length+salt_length,ctx->h))
    {
        return false;
    }

    size_t db_length=em_length-hash_length-1;
    memset(ctx->db,0,db_length);
    ctx->db[db_length-salt_length-1]=0x01;
    if(salt_length>0)
    {
        memcpy(&ctx->db[db_length-salt_length],salt,salt_length);
    }
    if(!hpss_mgf1(mgf1_hash,ctx->h,hash_length,em,db_length))
    {
        return false;
    }
    for(size_t i=0; i<db_length; i++)
    {
        em[i]^=ctx->db[i];
    }
    memcpy(&em[db_length],ctx->h,hash_length);
    em[em_length-1]=0xBC;

    size_t zero_bits=(em_length*8)-em_bits;
    if(zero_bits>0)
    {
        em[0]&=(uint8_t)(0xFF>>zero_bits);
    }
    return true;
}

bool hpss_emsa_pss_encode(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length)
{
    return hpss_emsa_pss_encode_core(ctx,hash,hash,mhash,mhash_length,em_bits,salt,salt_length,em,em_length);
}

bool hpss_emsa_pss_encode_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length)
{
    return hpss_emsa_pss_encode_core(ctx,hash,mgf1_hash,mhash,mhash_length,em_bits,salt,salt_length,em,em_length);
}

static bool hpss_emsa_pss_verify_core(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length,size_t expected_salt_length,bool enforce_salt_length)
{
    size_t hash_length=hpss_hash_length(hash);

    if((ctx==NULL) || (hash_length==0) || (mhash==NULL) || (mhash_length!=hash_length) || (em==NULL))
    {
        return false;
    }
    if((em_bits==0) || (em_bits>(SIZE_MAX-7)) || (em_length != ((em_bits+7)/8)))
    {
        return false;
    }
    if((em_length>HPSS_MAX_KEY_BYTES) || (em_length < hash_length+2))
    {
        return false;
    }
    if(em[em_length-1]!=0xBC)
    {
        return false;
    }

    size_t db_length=em_length-hash_length-1;
    size_t zero_bits=(em_length*8)-em_bits;
    if(zero_bits>0)
    {
        if((em[0]&(uint8_t)(0xFF<<(8-zero_bits)))!=0)
        {
            return false;
        }
    }

    memcpy(ctx->h,&em[db_length],hash_length);
    if(!hpss_mgf1(mgf1_hash,ctx->h,hash_length,ctx->db,db_length))
    {
        return false;
    }
    for(size_t i=0; i<db_length; i++)
    {
        ctx->db[i]^=em[i];
    }
    if(zero_bits>0)
    {
        ctx->db[0]&=(uint8_t)(0xFF>>zero_bits);
    }

    size_t index=0;
    while((index<db_length) && (ctx->db[index]==0))
    {
        index++;
    }
    if((index>=db_length) || (ctx->db[index]!=0x01))
    {
        return false;
    }
    index++;
    size_t salt_length=db_length-index;
    if((salt_length>HPSS_MAX_SALT_BYTES) || (enforce_salt_length && (salt_length!=expected_salt_length)))
    {
        return false;
    }

    uint8_t mprime[8+HPSS_MAX_HASH_BYTES+HPSS_MAX_KEY_BYTES];
    memset(mprime,0,8);
    memcpy(&mprime[8],mhash,hash_length);
    if(salt_length>0)
    {
        memmove(&mprime[8+hash_length],&ctx->db[index],salt_length);
    }
    if(!hpss_digest(hash,mprime,8+hash_length+salt_length,ctx->mhash))
    {
        return false;
    }
    return hconstant_time_memcmp(ctx->h,ctx->mhash,hash_length)==0;
}

bool hpss_emsa_pss_verify(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length)
{
    return hpss_emsa_pss_verify_core(ctx,hash,hash,mhash,mhash_length,em_bits,em,em_length,0,false);
}

bool hpss_emsa_pss_verify_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length)
{
    return hpss_emsa_pss_verify_core(ctx,hash,mgf1_hash,mhash,mhash_length,em_bits,em,em_length,0,false);
}

size_t hpss_key_bits(const hpss_key_t *key)
{
    return hrsa_key_bits(key);
}

static bool hpss_rsa_field_normalize(const uint8_t *field,size_t length,size_t raw_limit,const uint8_t **normalized,size_t *normalized_length)
{
    if((normalized==NULL) || (normalized_length==NULL))
    {
        return false;
    }
    *normalized=NULL;
    *normalized_length=0;
    if((field==NULL) && (length!=0))
    {
        return false;
    }
    if(length>raw_limit)
    {
        return false;
    }
    if(length==0)
    {
        return true;
    }
    if(field==NULL)
    {
        return false;
    }
    size_t offset=0;
    while((offset<length) && (field[offset]==0))
    {
        offset++;
    }
    size_t effective_length=length-offset;
    if(effective_length==0)
    {
        return false;
    }
    *normalized=&field[offset];
    *normalized_length=effective_length;
    return true;
}

static size_t hpss_modulus_bits(const uint8_t *n,size_t n_length)
{
    if((n==NULL) || (n_length==0) || (n_length>(SIZE_MAX/8)) || (n[0]==0))
    {
        return 0;
    }
    uint8_t top=n[0];
    size_t top_bits=0;
    while(top!=0)
    {
        top>>=1;
        top_bits++;
    }
    size_t bits=(n_length-1)*8+top_bits;
    return (bits==0)?0:bits;
}

size_t hpss_rsa_min_modulus_bits(void)
{
    return (size_t)(HRSA_RSA_MIN_MODULUS_BITS);
}

size_t hpss_rsa_max_modulus_bits(void)
{
    return (size_t)(HRSA_RSA_MAX_MODULUS_BITS);
}

size_t hpss_rsa_max_exponent_bits(void)
{
    return (size_t)(HRSA_RSA_MAX_EXPONENT_BITS);
}

bool hpss_rsa_modulus_policy_check(const uint8_t *n,size_t n_length,size_t *normalized_length,size_t *modulus_bits)
{
    if(normalized_length!=NULL)
    {
        *normalized_length=0;
    }
    if(modulus_bits!=NULL)
    {
        *modulus_bits=0;
    }
    const uint8_t *normalized=NULL;
    size_t length=0;
    if(!hpss_rsa_field_normalize(n,n_length,SIZE_MAX,&normalized,&length) || (length==0))
    {
        return false;
    }
    if(length>(SIZE_MAX/8))
    {
        return false;
    }
    size_t bits=hpss_modulus_bits(normalized,length);
    if(bits==0)
    {
        return false;
    }
    if((bits<hpss_rsa_min_modulus_bits()) || (bits>hpss_rsa_max_modulus_bits()))
    {
        return false;
    }
    if(normalized_length!=NULL)
    {
        *normalized_length=length;
    }
    if(modulus_bits!=NULL)
    {
        *modulus_bits=bits;
    }
    return true;
}

bool hpss_rsa_public_exponent_policy_check(const uint8_t *e,size_t e_length,size_t modulus_bytes)
{
    const uint8_t *normalized=NULL;
    size_t length=0;
    if(modulus_bytes==0)
    {
        return false;
    }
    if(!hpss_rsa_field_normalize(e,e_length,SIZE_MAX,&normalized,&length) || (length==0))
    {
        return false;
    }
    if((length>modulus_bytes) || (length>(SIZE_MAX/8)))
    {
        return false;
    }
    if((normalized[length-1]&1U)==0)
    {
        return false;
    }
    if((length==1) && (normalized[0]<3))
    {
        return false;
    }
    size_t top_bits=0;
    uint8_t top=normalized[0];
    while(top!=0)
    {
        top>>=1;
        top_bits++;
    }
    if(top_bits==0)
    {
        return false;
    }
    size_t bits=(length-1)*8+top_bits;
    if(bits>hpss_rsa_max_exponent_bits())
    {
        return false;
    }
    return true;
}

typedef struct
{
    const uint8_t *n;
    size_t         n_length;
    const uint8_t *e;
    size_t         e_length;
    const uint8_t *d;
    size_t         d_length;
    const uint8_t *p;
    size_t         p_length;
    const uint8_t *q;
    size_t         q_length;
    const uint8_t *dp;
    size_t         dp_length;
    const uint8_t *dq;
    size_t         dq_length;
    const uint8_t *qinv;
    size_t         qinv_length;
    bool           use_crt;
} hpss_fixed_key_view_t;

static bool hpss_fixed_key_view_build(const hpss_key_t *key,hpss_fixed_key_view_t *view)
{
    if((key==NULL) || (view==NULL))
    {
        return false;
    }
    memset(view,0,sizeof(*view));
    if(!hpss_rsa_field_normalize(key->n,key->n_length,HPSS_MAX_KEY_BYTES,&view->n,&view->n_length))
    {
        return false;
    }
    if(!hpss_rsa_modulus_policy_check(view->n,view->n_length,NULL,NULL))
    {
        return false;
    }
    if((view->n_length!=128) && (view->n_length!=256) && (view->n_length!=384) && (view->n_length!=512))
    {
        return false;
    }
    size_t key_bytes=view->n_length;
    if(!hpss_rsa_field_normalize(key->e,key->e_length,HPSS_MAX_KEY_BYTES,&view->e,&view->e_length)
            || !hpss_rsa_field_normalize(key->d,key->d_length,HPSS_MAX_KEY_BYTES,&view->d,&view->d_length)
            || !hpss_rsa_field_normalize(key->p,key->p_length,HPSS_MAX_KEY_BYTES,&view->p,&view->p_length)
            || !hpss_rsa_field_normalize(key->q,key->q_length,HPSS_MAX_KEY_BYTES,&view->q,&view->q_length)
            || !hpss_rsa_field_normalize(key->dp,key->dp_length,HPSS_MAX_KEY_BYTES,&view->dp,&view->dp_length)
            || !hpss_rsa_field_normalize(key->dq,key->dq_length,HPSS_MAX_KEY_BYTES,&view->dq,&view->dq_length)
            || !hpss_rsa_field_normalize(key->qinv,key->qinv_length,HPSS_MAX_KEY_BYTES,&view->qinv,&view->qinv_length))
    {
        return false;
    }
    if((view->e_length>key_bytes) || (view->d_length>key_bytes)
            || (view->p_length>key_bytes) || (view->q_length>key_bytes)
            || (view->dp_length>key_bytes) || (view->dq_length>key_bytes)
            || (view->qinv_length>key_bytes))
    {
        return false;
    }
    if((view->e_length>0) && !hpss_rsa_public_exponent_policy_check(view->e,view->e_length,key_bytes))
    {
        return false;
    }
    view->use_crt=(view->p_length>0) && (view->q_length>0) && (view->dp_length>0)
                  && (view->dq_length>0) && (view->qinv_length>0);
    return true;
}

static bool hpss_rsa_private(hpss_context_t *ctx,size_t bits,const hpss_fixed_key_view_t *key,const uint8_t *input,uint8_t *output)
{
    if((ctx==NULL) || (key==NULL) || (input==NULL) || (output==NULL))
    {
        return false;
    }
    if(key->use_crt)
    {
        hrsa_crt_context_t *crt_ctx=hrsa_crt_context_create();
        if(crt_ctx==NULL)
        {
            return false;
        }
        bool ok=false;
        switch(bits)
        {
        case 1024:
        {
            hrsa1024_private_key_crt_t crt_key;
            memset(&crt_key,0,sizeof(crt_key));
            huint1024_load_be(&crt_key.p,key->p,key->p_length);
            huint1024_load_be(&crt_key.q,key->q,key->q_length);
            huint1024_load_be(&crt_key.dp,key->dp,key->dp_length);
            huint1024_load_be(&crt_key.dq,key->dq,key->dq_length);
            huint1024_load_be(&crt_key.qinv,key->qinv,key->qinv_length);
            ok=hrsa1024_encipher_crt(crt_ctx,output,input,&crt_key);
            hsecure_zero(&crt_key,sizeof(crt_key));
        }
        break;
        case 2048:
        {
            hrsa2048_private_key_crt_t crt_key;
            memset(&crt_key,0,sizeof(crt_key));
            huint2048_load_be(&crt_key.p,key->p,key->p_length);
            huint2048_load_be(&crt_key.q,key->q,key->q_length);
            huint2048_load_be(&crt_key.dp,key->dp,key->dp_length);
            huint2048_load_be(&crt_key.dq,key->dq,key->dq_length);
            huint2048_load_be(&crt_key.qinv,key->qinv,key->qinv_length);
            ok=hrsa2048_encipher_crt(crt_ctx,output,input,&crt_key);
            hsecure_zero(&crt_key,sizeof(crt_key));
        }
        break;
        case 3072:
        {
            hrsa3072_private_key_crt_t crt_key;
            memset(&crt_key,0,sizeof(crt_key));
            huint3072_load_be(&crt_key.p,key->p,key->p_length);
            huint3072_load_be(&crt_key.q,key->q,key->q_length);
            huint3072_load_be(&crt_key.dp,key->dp,key->dp_length);
            huint3072_load_be(&crt_key.dq,key->dq,key->dq_length);
            huint3072_load_be(&crt_key.qinv,key->qinv,key->qinv_length);
            ok=hrsa3072_encipher_crt(crt_ctx,output,input,&crt_key);
            hsecure_zero(&crt_key,sizeof(crt_key));
        }
        break;
        case 4096:
        {
            hrsa4096_private_key_crt_t crt_key;
            memset(&crt_key,0,sizeof(crt_key));
            huint4096_load_be(&crt_key.p,key->p,key->p_length);
            huint4096_load_be(&crt_key.q,key->q,key->q_length);
            huint4096_load_be(&crt_key.dp,key->dp,key->dp_length);
            huint4096_load_be(&crt_key.dq,key->dq,key->dq_length);
            huint4096_load_be(&crt_key.qinv,key->qinv,key->qinv_length);
            ok=hrsa4096_encipher_crt(crt_ctx,output,input,&crt_key);
            hsecure_zero(&crt_key,sizeof(crt_key));
        }
        break;
        default:
            break;
        }
        hrsa_crt_context_destroy(crt_ctx);
        return ok;
    }
    switch(bits)
    {
    case 1024:
    {
        hrsa1024_private_key_t rsa_key;
        hrsa1024_context_t *rsa_ctx=&ctx->rsa.rsa1024;
        hrsa1024_private_key_load_n(&rsa_key,key->n,key->n_length);
        hrsa1024_private_key_load_d(&rsa_key,key->d,key->d_length);
        bool ok=hrsa1024_encipher(rsa_ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 2048:
    {
        hrsa2048_private_key_t rsa_key;
        hrsa2048_context_t *rsa_ctx=&ctx->rsa.rsa2048;
        hrsa2048_private_key_load_n(&rsa_key,key->n,key->n_length);
        hrsa2048_private_key_load_d(&rsa_key,key->d,key->d_length);
        bool ok=hrsa2048_encipher(rsa_ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 3072:
    {
        hrsa3072_private_key_t rsa_key;
        hrsa3072_context_t *rsa_ctx=&ctx->rsa.rsa3072;
        hrsa3072_private_key_load_n(&rsa_key,key->n,key->n_length);
        hrsa3072_private_key_load_d(&rsa_key,key->d,key->d_length);
        bool ok=hrsa3072_encipher(rsa_ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 4096:
    {
        hrsa4096_private_key_t rsa_key;
        hrsa4096_context_t *rsa_ctx=&ctx->rsa.rsa4096;
        hrsa4096_private_key_load_n(&rsa_key,key->n,key->n_length);
        hrsa4096_private_key_load_d(&rsa_key,key->d,key->d_length);
        bool ok=hrsa4096_encipher(rsa_ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    default:
        break;
    }
    return false;
}

static bool hpss_rsa_public(hpss_context_t *ctx,size_t bits,const hpss_fixed_key_view_t *key,const uint8_t *input,uint8_t *output)
{
    if((ctx==NULL) || (key==NULL) || (key->n==NULL) || (key->n_length==0)
            || (key->e==NULL) || (key->e_length==0) || (input==NULL) || (output==NULL))
    {
        return false;
    }
    const uint8_t *n=key->n;
    size_t n_length=key->n_length;
    const uint8_t *e=key->e;
    size_t e_length=key->e_length;
    if(!hpss_rsa_modulus_policy_check(n,n_length,NULL,NULL)
            || !hpss_rsa_public_exponent_policy_check(e,e_length,n_length))
    {
        return false;
    }
    switch(bits)
    {
    case 1024:
    {
        hrsa1024_public_key_t rsa_key;
        hrsa1024_context_t *rsa_ctx=&ctx->rsa.rsa1024;
        hrsa1024_public_key_load_n(&rsa_key,n,n_length);
        hrsa1024_public_key_load_e(&rsa_key,e,e_length);
        return hrsa1024_decipher(rsa_ctx,output,input,&rsa_key);
    }
    case 2048:
    {
        hrsa2048_public_key_t rsa_key;
        hrsa2048_context_t *rsa_ctx=&ctx->rsa.rsa2048;
        hrsa2048_public_key_load_n(&rsa_key,n,n_length);
        hrsa2048_public_key_load_e(&rsa_key,e,e_length);
        return hrsa2048_decipher(rsa_ctx,output,input,&rsa_key);
    }
    case 3072:
    {
        hrsa3072_public_key_t rsa_key;
        hrsa3072_context_t *rsa_ctx=&ctx->rsa.rsa3072;
        hrsa3072_public_key_load_n(&rsa_key,n,n_length);
        hrsa3072_public_key_load_e(&rsa_key,e,e_length);
        return hrsa3072_decipher(rsa_ctx,output,input,&rsa_key);
    }
    case 4096:
    {
        hrsa4096_public_key_t rsa_key;
        hrsa4096_context_t *rsa_ctx=&ctx->rsa.rsa4096;
        hrsa4096_public_key_load_n(&rsa_key,n,n_length);
        hrsa4096_public_key_load_e(&rsa_key,e,e_length);
        return hrsa4096_decipher(rsa_ctx,output,input,&rsa_key);
    }
    default:
        break;
    }
    return false;
}

static bool hpss_sign_with_salt_core(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    size_t hash_length=hpss_hash_length(hash);

    if(signature_length==NULL)
    {
        return false;
    }
    size_t capacity=*signature_length;
    *signature_length=0;
    if((ctx==NULL) || (hash_length==0) || (signature==NULL) || ((message==NULL) && (message_length!=0)))
    {
        return false;
    }
    hpss_fixed_key_view_t key_view;
    if(!hpss_fixed_key_view_build(key,&key_view) || (key_view.d_length==0))
    {
        return false;
    }
    size_t bits=key_view.n_length*8;
    size_t key_bytes=key_view.n_length;
    if(capacity<key_bytes)
    {
        return false;
    }
    size_t mod_bits=hpss_modulus_bits(key_view.n,key_view.n_length);
    if(mod_bits<=1)
    {
        return false;
    }
    size_t em_bits=mod_bits-1;
    if(em_bits>(SIZE_MAX-7))
    {
        return false;
    }
    size_t em_length=(em_bits+7)/8;
    if((em_length==0) || (em_length>key_bytes))
    {
        return false;
    }
    if(!hpss_digest(hash,message,message_length,ctx->mhash))
    {
        return false;
    }
    size_t padding=key_bytes-em_length;
    if(padding>0)
    {
        memset(ctx->em,0,padding);
    }
    if(!hpss_emsa_pss_encode_core(ctx,hash,mgf1_hash,ctx->mhash,hash_length,em_bits,salt,salt_length,&ctx->em[padding],em_length))
    {
        return false;
    }
    if(!hpss_rsa_private(ctx,bits,&key_view,ctx->em,signature))
    {
        hsecure_zero(signature,key_bytes);
        return false;
    }
    *signature_length=key_bytes;
    return true;
}

bool hpss_sign_with_salt(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    return hpss_sign_with_salt_core(ctx,hash,hash,message,message_length,key,salt,salt_length,signature,signature_length);
}

bool hpss_sign_with_salt_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    return hpss_sign_with_salt_core(ctx,hash,mgf1_hash,message,message_length,key,salt,salt_length,signature,signature_length);
}

bool hpss_sign(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,uint8_t *signature,size_t *signature_length)
{
    uint8_t salt[HPSS_MAX_SALT_BYTES];
    size_t hash_length=hpss_hash_length(hash);
    if((ctx==NULL) || (hash_length==0) || (signature_length==NULL))
    {
        return false;
    }
    hpss_fixed_key_view_t key_view;
    if(!hpss_fixed_key_view_build(key,&key_view) || (key_view.d_length==0))
    {
        *signature_length=0;
        return false;
    }
    size_t key_bytes=key_view.n_length;
    if(hgetrandom(salt,hash_length,0) != (hgetrandom_ssize_t)hash_length)
    {
        hsecure_zero(salt,sizeof(salt));
        *signature_length=0;
        if((signature!=NULL) && (key_bytes>0) && (key_bytes<=HPSS_MAX_KEY_BYTES))
        {
            hsecure_zero(signature,key_bytes);
        }
        return false;
    }
    bool ok=hpss_sign_with_salt(ctx,hash,message,message_length,key,salt,hash_length,signature,signature_length);
    hsecure_zero(salt,sizeof(salt));
    return ok;
}

static bool hpss_verify_core_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length,size_t expected_salt_length,bool enforce_salt_length)
{
    size_t hash_length=hpss_hash_length(hash);

    if((ctx==NULL) || (hash_length==0) || (signature==NULL) || ((message==NULL) && (message_length!=0)))
    {
        return false;
    }
    hpss_fixed_key_view_t key_view;
    if(!hpss_fixed_key_view_build(key,&key_view) || (key_view.e_length==0))
    {
        return false;
    }
    size_t bits=key_view.n_length*8;
    size_t key_bytes=key_view.n_length;
    if(signature_length != key_bytes)
    {
        return false;
    }
    size_t mod_bits=hpss_modulus_bits(key_view.n,key_view.n_length);
    if(mod_bits<=1)
    {
        return false;
    }
    size_t em_bits=mod_bits-1;
    if(em_bits>(SIZE_MAX-7))
    {
        return false;
    }
    size_t em_length=(em_bits+7)/8;
    if((em_length==0) || (em_length>key_bytes))
    {
        return false;
    }
    if(!hpss_digest(hash,message,message_length,ctx->mhash))
    {
        return false;
    }
    if(!hpss_rsa_public(ctx,bits,&key_view,signature,ctx->em))
    {
        return false;
    }
    size_t padding=key_bytes-em_length;
    for(size_t i=0; i<padding; i++)
    {
        if(ctx->em[i]!=0)
        {
            return false;
        }
    }
    return hpss_emsa_pss_verify_core(ctx,hash,mgf1_hash,ctx->mhash,hash_length,em_bits,&ctx->em[padding],em_length,expected_salt_length,enforce_salt_length);
}

bool hpss_verify(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length)
{
    return hpss_verify_core_ex(ctx,hash,hash,message,message_length,key,signature,signature_length,0,false);
}

bool hpss_verify_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length)
{
    return hpss_verify_core_ex(ctx,hash,mgf1_hash,message,message_length,key,signature,signature_length,0,false);
}

bool hpss_verify_with_salt_length_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length,size_t salt_length)
{
    return hpss_verify_core_ex(ctx,hash,mgf1_hash,message,message_length,key,signature,signature_length,salt_length,true);
}

size_t hpss_context_size(void)
{
    return sizeof(hpss_context_t);
}

size_t hpss_context_alignment(void)
{
    return _Alignof(hpss_context_t);
}

hpss_context_t *hpss_context_init(void *buffer,size_t buffer_size)
{
    if((buffer==NULL) || (buffer_size<sizeof(hpss_context_t)))
    {
        return NULL;
    }
    if(((uintptr_t)buffer)%_Alignof(hpss_context_t)!=0)
    {
        return NULL;
    }
    hpss_context_t *ctx=(hpss_context_t *)buffer;
    memset(ctx,0,sizeof(*ctx));
    return ctx;
}

void hpss_context_deinit(hpss_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hsecure_zero(ctx,sizeof(*ctx));
    }
}

hpss_context_t *hpss_context_create(void)
{
    void *buffer=hmalloc(sizeof(hpss_context_t));
    if(buffer==NULL)
    {
        return NULL;
    }
    hpss_context_t *ctx=hpss_context_init(buffer,sizeof(hpss_context_t));
    if(ctx==NULL)
    {
        hfree(buffer);
    }
    return ctx;
}

void hpss_context_destroy(hpss_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hpss_context_deinit(ctx);
        hfree(ctx);
    }
}


#define HPSS_DYNAMIC_CONTEXT_MAGIC ((size_t)0x48504450U)

struct hpss_dynamic_context
{
    size_t magic;
    size_t key_bytes;
    size_t size;
};

struct hpss_dynamic_context_align_probe
{
    char c;
    struct hpss_dynamic_context ctx;
};

static size_t hpss_dynamic_context_alignment_internal(void)
{
    size_t align=offsetof(struct hpss_dynamic_context_align_probe,ctx);
    if(align==0)
    {
        align=1;
    }
    return align;
}

static size_t hpss_dynamic_context_header_offset(void)
{
    size_t size=sizeof(struct hpss_dynamic_context);
    size_t align=hpss_dynamic_context_alignment_internal();
    if((align==0) || (size>(SIZE_MAX-(align-1))))
    {
        return 0;
    }
    size_t aligned=size+align-1;
    aligned-=aligned%align;
    return aligned;
}

size_t hpss_dynamic_key_bits(const hpss_dynamic_key_t *key)
{
    if((key==NULL) || (key->n==NULL) || (key->n_length==0))
    {
        return 0;
    }
    size_t offset=0;
    while((offset<key->n_length) && (key->n[offset]==0))
    {
        offset++;
    }
    size_t length=key->n_length-offset;
    if((length==0) || (length>(SIZE_MAX/8)))
    {
        return 0;
    }
    return length*8;
}

static bool hpss_dynamic_key_modulus(const hpss_dynamic_key_t *key,const uint8_t **n,size_t *n_length,size_t *key_bytes)
{
    if((key==NULL) || (n==NULL) || (n_length==NULL) || (key_bytes==NULL)
            || (key->n==NULL) || (key->n_length==0))
    {
        return false;
    }
    size_t offset=0;
    while((offset<key->n_length) && (key->n[offset]==0))
    {
        offset++;
    }
    size_t length=key->n_length-offset;
    if((length==0) || (length>(SIZE_MAX/8)))
    {
        return false;
    }
    *n=&key->n[offset];
    *n_length=length;
    *key_bytes=length;
    return true;
}

size_t hpss_dynamic_modulus_bits(const hpss_dynamic_key_t *key)
{
    const uint8_t *n=NULL;
    size_t n_length=0;
    size_t key_bytes=0;
    if(!hpss_dynamic_key_modulus(key,&n,&n_length,&key_bytes))
    {
        return 0;
    }
    return hpss_modulus_bits(n,n_length);
}

static bool hpss_dynamic_field_normalize(const uint8_t *field,size_t length,size_t max_length,const uint8_t **normalized,size_t *normalized_length)
{
    if(!hpss_rsa_field_normalize(field,length,SIZE_MAX,normalized,normalized_length))
    {
        return false;
    }
    if(*normalized_length>max_length)
    {
        *normalized=NULL;
        *normalized_length=0;
        return false;
    }
    return true;
}

static bool hpss_dynamic_align_up(size_t value,size_t align,size_t *result)
{
    if((result==NULL) || (align==0) || (value>(SIZE_MAX-(align-1))))
    {
        return false;
    }
    size_t aligned=value+align-1;
    aligned-=aligned%align;
    *result=aligned;
    return true;
}

static bool hpss_dynamic_size_add(size_t left,size_t right,size_t *result)
{
    if((result==NULL) || (left>(SIZE_MAX-right)))
    {
        return false;
    }
    *result=left+right;
    return true;
}

static bool hpss_dynamic_context_data_size(size_t key_bytes,size_t *data_size)
{
    if((key_bytes==0) || (data_size==NULL))
    {
        return false;
    }
    size_t overhead=8+3*HPSS_MAX_HASH_BYTES;
    if(key_bytes>((SIZE_MAX-overhead)/3))
    {
        return false;
    }
    *data_size=key_bytes*3+overhead;
    return true;
}

static size_t hpss_dynamic_rsa_scratch_size(size_t key_bytes)
{
    if((key_bytes==0) || (key_bytes>(SIZE_MAX/8)))
    {
        return 0;
    }
    size_t bits=key_bytes*8;
    if(bits==0)
    {
        return 0;
    }
    size_t align=hpss_dynamic_context_alignment_internal();
    size_t public_size=hrsa_public_key_size(bits);
    size_t private_size=hrsa_private_key_size(bits);
    size_t crt_size=hrsa_private_key_crt_size(bits);
    size_t rsa_ctx_size=hrsa_context_size(bits);
    size_t crt_ctx_size=hrsa_crt_context_size_for_bits(bits);
    if((align==0) || (public_size==0) || (private_size==0) || (crt_size==0)
            || (rsa_ctx_size==0) || (crt_ctx_size==0))
    {
        return 0;
    }
    size_t public_total=0;
    size_t private_total=0;
    size_t crt_total=0;
    if(!hpss_dynamic_align_up(public_size,align,&public_total)
            || !hpss_dynamic_size_add(public_total,rsa_ctx_size,&public_total)
            || !hpss_dynamic_align_up(private_size,align,&private_total)
            || !hpss_dynamic_size_add(private_total,rsa_ctx_size,&private_total)
            || !hpss_dynamic_align_up(crt_size,align,&crt_total)
            || !hpss_dynamic_size_add(crt_total,crt_ctx_size,&crt_total))
    {
        return 0;
    }
    size_t scratch_size=public_total;
    if(private_total>scratch_size)
    {
        scratch_size=private_total;
    }
    if(crt_total>scratch_size)
    {
        scratch_size=crt_total;
    }
    return scratch_size;
}

size_t hpss_dynamic_context_size(size_t key_bytes)
{
    if((hpss_rsa_max_modulus_bits()>0) && ((hpss_rsa_max_modulus_bits()>(SIZE_MAX-7))))
    {
        return 0;
    }
    size_t min_bytes=(hpss_rsa_min_modulus_bits()+7)/8;
    size_t max_bytes=(hpss_rsa_max_modulus_bits()+7)/8;
    if((key_bytes==0) || (key_bytes<min_bytes) || (key_bytes>max_bytes))
    {
        return 0;
    }
    size_t header_offset=hpss_dynamic_context_header_offset();
    size_t align=hpss_dynamic_context_alignment_internal();
    if((header_offset==0) || (align==0))
    {
        return 0;
    }
    size_t data_size=0;
    if(!hpss_dynamic_context_data_size(key_bytes,&data_size))
    {
        return 0;
    }
    size_t scratch_size=hpss_dynamic_rsa_scratch_size(key_bytes);
    if(scratch_size==0)
    {
        return 0;
    }
    size_t total=0;
    if(!hpss_dynamic_size_add(header_offset,data_size,&total)
            || !hpss_dynamic_size_add(total,align-1,&total)
            || !hpss_dynamic_size_add(total,scratch_size,&total))
    {
        return 0;
    }
    return total;
}

size_t hpss_dynamic_context_alignment(void)
{
    return hpss_dynamic_context_alignment_internal();
}

static bool hpss_dynamic_context_is_valid(const hpss_dynamic_context_t *ctx)
{
    if(ctx==NULL)
    {
        return false;
    }
    size_t align=hpss_dynamic_context_alignment_internal();
    if((align==0) || (((uintptr_t)ctx)%align)!=0)
    {
        return false;
    }
    if((ctx->magic!=HPSS_DYNAMIC_CONTEXT_MAGIC) || (ctx->key_bytes==0))
    {
        return false;
    }
    size_t needed=hpss_dynamic_context_size(ctx->key_bytes);
    if((needed==0) || (ctx->size!=needed))
    {
        return false;
    }
    return true;
}

static uint8_t *hpss_dynamic_context_data(hpss_dynamic_context_t *ctx)
{
    size_t offset=hpss_dynamic_context_header_offset();
    if(offset==0)
    {
        return NULL;
    }
    return (uint8_t *)(void *)ctx+offset;
}

static uint8_t *hpss_dynamic_context_scratch(hpss_dynamic_context_t *ctx)
{
    if((ctx==NULL) || !hpss_dynamic_context_is_valid(ctx))
    {
        return NULL;
    }
    size_t header_offset=hpss_dynamic_context_header_offset();
    size_t align=hpss_dynamic_context_alignment_internal();
    size_t data_size=0;
    size_t raw_offset=0;
    size_t scratch_offset=0;
    if((header_offset==0) || (align==0)
            || !hpss_dynamic_context_data_size(ctx->key_bytes,&data_size)
            || !hpss_dynamic_size_add(header_offset,data_size,&raw_offset)
            || !hpss_dynamic_align_up(raw_offset,align,&scratch_offset))
    {
        return NULL;
    }
    size_t scratch_size=hpss_dynamic_rsa_scratch_size(ctx->key_bytes);
    if((scratch_size==0) || (scratch_offset>ctx->size)
            || (scratch_size>(ctx->size-scratch_offset)))
    {
        return NULL;
    }
    return (uint8_t *)(void *)ctx+scratch_offset;
}

static uint8_t *hpss_dynamic_context_em(hpss_dynamic_context_t *ctx)
{
    return hpss_dynamic_context_data(ctx);
}

static uint8_t *hpss_dynamic_context_db(hpss_dynamic_context_t *ctx)
{
    uint8_t *base=hpss_dynamic_context_data(ctx);
    if(base==NULL)
    {
        return NULL;
    }
    return base+ctx->key_bytes;
}

static uint8_t *hpss_dynamic_context_mprime(hpss_dynamic_context_t *ctx)
{
    uint8_t *base=hpss_dynamic_context_data(ctx);
    if(base==NULL)
    {
        return NULL;
    }
    return base+ctx->key_bytes*2;
}

static uint8_t *hpss_dynamic_context_h(hpss_dynamic_context_t *ctx)
{
    uint8_t *base=hpss_dynamic_context_data(ctx);
    if(base==NULL)
    {
        return NULL;
    }
    return base+ctx->key_bytes*3+8+HPSS_MAX_HASH_BYTES;
}

static uint8_t *hpss_dynamic_context_mhash(hpss_dynamic_context_t *ctx)
{
    uint8_t *base=hpss_dynamic_context_data(ctx);
    if(base==NULL)
    {
        return NULL;
    }
    return base+ctx->key_bytes*3+8+HPSS_MAX_HASH_BYTES*2;
}

hpss_dynamic_context_t *hpss_dynamic_context_init(void *buffer,size_t buffer_size,size_t key_bytes)
{
    if(buffer==NULL)
    {
        return NULL;
    }
    size_t needed=hpss_dynamic_context_size(key_bytes);
    if((needed==0) || (buffer_size<needed))
    {
        return NULL;
    }
    size_t align=hpss_dynamic_context_alignment_internal();
    if((align==0) || (((uintptr_t)buffer)%align)!=0)
    {
        return NULL;
    }
    memset(buffer,0,needed);
    hpss_dynamic_context_t *ctx=(hpss_dynamic_context_t *)buffer;
    ctx->magic=HPSS_DYNAMIC_CONTEXT_MAGIC;
    ctx->key_bytes=key_bytes;
    ctx->size=needed;
    return ctx;
}

void hpss_dynamic_context_deinit(hpss_dynamic_context_t *ctx)
{
    if(ctx==NULL)
    {
        return;
    }
    if(hpss_dynamic_context_is_valid(ctx))
    {
        hsecure_zero(ctx,ctx->size);
    }
    else
    {
        hsecure_zero(ctx,sizeof(*ctx));
    }
}

hpss_dynamic_context_t *hpss_dynamic_context_create(size_t key_bytes)
{
    size_t size=hpss_dynamic_context_size(key_bytes);
    if(size==0)
    {
        return NULL;
    }
    void *buffer=hmalloc(size);
    if(buffer==NULL)
    {
        return NULL;
    }
    hpss_dynamic_context_t *ctx=hpss_dynamic_context_init(buffer,size,key_bytes);
    if(ctx==NULL)
    {
        hfree(buffer);
    }
    return ctx;
}

void hpss_dynamic_context_destroy(hpss_dynamic_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hpss_dynamic_context_deinit(ctx);
        hfree(ctx);
    }
}

static bool hpss_dynamic_emsa_pss_encode_core(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length)
{
    if(!hpss_dynamic_context_is_valid(ctx))
    {
        return false;
    }
    size_t hash_length=hpss_hash_length(hash);
    size_t mgf1_length=hpss_hash_length(mgf1_hash);
    if((hash_length==0) || (mgf1_length==0) || (mhash==NULL) || (mhash_length!=hash_length) || (em==NULL))
    {
        return false;
    }
    if((em_bits==0) || (em_bits>(SIZE_MAX-7)) || (em_length!=((em_bits+7)/8)))
    {
        return false;
    }
    if((em_length>ctx->key_bytes) || (em_length>(SIZE_MAX/8)))
    {
        return false;
    }
    if((salt_length>0) && (salt==NULL))
    {
        return false;
    }
    if((em_length<hash_length+2) || (salt_length>(em_length-hash_length-2)))
    {
        return false;
    }
    uint8_t *db=hpss_dynamic_context_db(ctx);
    uint8_t *h=hpss_dynamic_context_h(ctx);
    uint8_t *mprime=hpss_dynamic_context_mprime(ctx);
    if((db==NULL) || (h==NULL) || (mprime==NULL))
    {
        return false;
    }
    size_t mprime_length=8+hash_length+salt_length;
    memset(mprime,0,8);
    memcpy(&mprime[8],mhash,hash_length);
    if(salt_length>0)
    {
        memcpy(&mprime[8+hash_length],salt,salt_length);
    }
    if(!hpss_digest(hash,mprime,mprime_length,h))
    {
        return false;
    }
    size_t db_length=em_length-hash_length-1;
    memset(db,0,db_length);
    db[db_length-salt_length-1]=0x01;
    if(salt_length>0)
    {
        memcpy(&db[db_length-salt_length],salt,salt_length);
    }
    if(!hpss_mgf1(mgf1_hash,h,hash_length,em,db_length))
    {
        return false;
    }
    for(size_t i=0; i<db_length; i++)
    {
        em[i]^=db[i];
    }
    memcpy(&em[db_length],h,hash_length);
    em[em_length-1]=0xBC;
    size_t zero_bits=(em_length*8)-em_bits;
    if(zero_bits>0)
    {
        em[0]&=(uint8_t)(0xFF>>zero_bits);
    }
    return true;
}

static bool hpss_dynamic_emsa_pss_verify_core(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length,size_t expected_salt_length,bool enforce_salt_length)
{
    if(!hpss_dynamic_context_is_valid(ctx))
    {
        return false;
    }
    size_t hash_length=hpss_hash_length(hash);
    size_t mgf1_length=hpss_hash_length(mgf1_hash);
    if((hash_length==0) || (mgf1_length==0) || (mhash==NULL) || (mhash_length!=hash_length) || (em==NULL))
    {
        return false;
    }
    if((em_bits==0) || (em_bits>(SIZE_MAX-7)) || (em_length!=((em_bits+7)/8)))
    {
        return false;
    }
    if((em_length>ctx->key_bytes) || (em_length>(SIZE_MAX/8)))
    {
        return false;
    }
    if(em_length<hash_length+2)
    {
        return false;
    }
    if(em[em_length-1]!=0xBC)
    {
        return false;
    }
    uint8_t *db=hpss_dynamic_context_db(ctx);
    uint8_t *h=hpss_dynamic_context_h(ctx);
    uint8_t *mprime=hpss_dynamic_context_mprime(ctx);
    uint8_t *mhash_calc=hpss_dynamic_context_mhash(ctx);
    if((db==NULL) || (h==NULL) || (mprime==NULL) || (mhash_calc==NULL))
    {
        return false;
    }
    size_t db_length=em_length-hash_length-1;
    size_t zero_bits=(em_length*8)-em_bits;
    if(zero_bits>0)
    {
        if((em[0]&(uint8_t)(0xFF<<(8-zero_bits)))!=0)
        {
            return false;
        }
    }
    memcpy(h,&em[db_length],hash_length);
    if(!hpss_mgf1(mgf1_hash,h,hash_length,db,db_length))
    {
        return false;
    }
    for(size_t i=0; i<db_length; i++)
    {
        db[i]^=em[i];
    }
    if(zero_bits>0)
    {
        db[0]&=(uint8_t)(0xFF>>zero_bits);
    }
    size_t index=0;
    while((index<db_length) && (db[index]==0))
    {
        index++;
    }
    if((index>=db_length) || (db[index]!=0x01))
    {
        return false;
    }
    index++;
    size_t salt_length=db_length-index;
    if(enforce_salt_length && (salt_length!=expected_salt_length))
    {
        return false;
    }
    if((salt_length>0) && (salt_length>(SIZE_MAX-8-hash_length)))
    {
        return false;
    }
    size_t mprime_length=8+hash_length+salt_length;
    memset(mprime,0,8);
    memcpy(&mprime[8],mhash,hash_length);
    if(salt_length>0)
    {
        memmove(&mprime[8+hash_length],&db[index],salt_length);
    }
    if(!hpss_digest(hash,mprime,mprime_length,mhash_calc))
    {
        return false;
    }
    return hconstant_time_memcmp(h,mhash_calc,hash_length)==0;
}

bool hpss_dynamic_emsa_pss_encode(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length)
{
    return hpss_dynamic_emsa_pss_encode_core(ctx,hash,mgf1_hash,mhash,mhash_length,em_bits,salt,salt_length,em,em_length);
}

bool hpss_dynamic_emsa_pss_verify(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length)
{
    return hpss_dynamic_emsa_pss_verify_core(ctx,hash,mgf1_hash,mhash,mhash_length,em_bits,em,em_length,0,false);
}

bool hpss_dynamic_emsa_pss_verify_with_salt_length(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length,size_t salt_length)
{
    return hpss_dynamic_emsa_pss_verify_core(ctx,hash,mgf1_hash,mhash,mhash_length,em_bits,em,em_length,salt_length,true);
}

typedef struct
{
    const uint8_t *e;
    size_t         e_length;
    const uint8_t *d;
    size_t         d_length;
    const uint8_t *p;
    size_t         p_length;
    const uint8_t *q;
    size_t         q_length;
    const uint8_t *dp;
    size_t         dp_length;
    const uint8_t *dq;
    size_t         dq_length;
    const uint8_t *qinv;
    size_t         qinv_length;
    bool           use_crt;
} hpss_dynamic_private_view_t;

static bool hpss_dynamic_private_view_build(const hpss_dynamic_key_t *key,size_t key_bytes,hpss_dynamic_private_view_t *view)
{
    if((key==NULL) || (view==NULL) || (key_bytes==0))
    {
        return false;
    }
    memset(view,0,sizeof(*view));
    if(!hpss_dynamic_field_normalize(key->e,key->e_length,key_bytes,&view->e,&view->e_length)
            || !hpss_dynamic_field_normalize(key->d,key->d_length,key_bytes,&view->d,&view->d_length)
            || !hpss_dynamic_field_normalize(key->p,key->p_length,key_bytes,&view->p,&view->p_length)
            || !hpss_dynamic_field_normalize(key->q,key->q_length,key_bytes,&view->q,&view->q_length)
            || !hpss_dynamic_field_normalize(key->dp,key->dp_length,key_bytes,&view->dp,&view->dp_length)
            || !hpss_dynamic_field_normalize(key->dq,key->dq_length,key_bytes,&view->dq,&view->dq_length)
            || !hpss_dynamic_field_normalize(key->qinv,key->qinv_length,key_bytes,&view->qinv,&view->qinv_length))
    {
        return false;
    }
    if((view->e_length>0) && !hpss_rsa_public_exponent_policy_check(view->e,view->e_length,key_bytes))
    {
        return false;
    }
    view->use_crt=(view->p_length>0) && (view->q_length>0) && (view->dp_length>0)
                  && (view->dq_length>0) && (view->qinv_length>0);
    if(!view->use_crt && (view->d_length==0))
    {
        return false;
    }
    return true;
}

static bool hpss_dynamic_rsa_public(hpss_dynamic_context_t *ctx,size_t key_bytes,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *input,uint8_t *output)
{
    if((ctx==NULL) || (key_bytes==0) || (n==NULL) || (n_length==0) || (input==NULL) || (output==NULL))
    {
        return false;
    }
    if(key_bytes>(SIZE_MAX/8))
    {
        return false;
    }
    if(!hpss_rsa_modulus_policy_check(n,n_length,NULL,NULL))
    {
        return false;
    }
    const uint8_t *normalized_e=NULL;
    size_t normalized_e_length=0;
    if(!hpss_dynamic_field_normalize(e,e_length,key_bytes,&normalized_e,&normalized_e_length)
            || (normalized_e_length==0)
            || !hpss_rsa_public_exponent_policy_check(normalized_e,normalized_e_length,key_bytes))
    {
        return false;
    }
    size_t bits=key_bytes*8;
    size_t align=hpss_dynamic_context_alignment_internal();
    size_t public_size=hrsa_public_key_size(bits);
    size_t ctx_size=hrsa_context_size(bits);
    size_t scratch_size=hpss_dynamic_rsa_scratch_size(key_bytes);
    size_t ctx_offset=0;
    if((align==0) || (public_size==0) || (ctx_size==0) || (scratch_size==0)
            || !hpss_dynamic_align_up(public_size,align,&ctx_offset)
            || (ctx_offset>scratch_size) || (ctx_size>(scratch_size-ctx_offset)))
    {
        return false;
    }
    uint8_t *scratch=hpss_dynamic_context_scratch(ctx);
    if(scratch==NULL)
    {
        return false;
    }
    bool ok=false;
    hrsa_public_key_t *public_key=hrsa_public_key_init(scratch,public_size,bits);
    hrsa_context_t *rsa_ctx=hrsa_context_init(scratch+ctx_offset,ctx_size,bits);
    if((public_key!=NULL) && (rsa_ctx!=NULL))
    {
        hrsa_public_key_load_n(public_key,n,n_length);
        hrsa_public_key_load_e(public_key,normalized_e,normalized_e_length);
        ok=hrsa_decipher(rsa_ctx,output,input,public_key);
    }
    hsecure_zero(scratch,scratch_size);
    return ok;
}

static bool hpss_dynamic_rsa_private(hpss_dynamic_context_t *ctx,size_t key_bytes,const hpss_dynamic_private_view_t *key,const uint8_t *n,size_t n_length,const uint8_t *input,uint8_t *output)
{
    if((ctx==NULL) || (key==NULL) || (key_bytes==0) || (n==NULL) || (n_length==0) || (input==NULL) || (output==NULL))
    {
        return false;
    }
    if(key_bytes>(SIZE_MAX/8))
    {
        return false;
    }
    size_t bits=key_bytes*8;
    size_t align=hpss_dynamic_context_alignment_internal();
    size_t scratch_size=hpss_dynamic_rsa_scratch_size(key_bytes);
    uint8_t *scratch=hpss_dynamic_context_scratch(ctx);
    if((align==0) || (scratch_size==0) || (scratch==NULL))
    {
        return false;
    }
    static const uint8_t h_one[]= {0x01};
    bool ok=false;
    if(key->use_crt)
    {
        size_t crt_size=hrsa_private_key_crt_size(bits);
        size_t crt_ctx_size=hrsa_crt_context_size_for_bits(bits);
        size_t crt_ctx_offset=0;
        if((crt_size==0) || (crt_ctx_size==0)
                || !hpss_dynamic_align_up(crt_size,align,&crt_ctx_offset)
                || (crt_ctx_offset>scratch_size) || (crt_ctx_size>(scratch_size-crt_ctx_offset)))
        {
            hsecure_zero(scratch,scratch_size);
            return false;
        }
        hrsa_private_key_crt_t *crt_key=hrsa_private_key_crt_init(scratch,crt_size,bits);
        hrsa_crt_context_t *crt_ctx=hrsa_crt_context_init_for_bits(scratch+crt_ctx_offset,crt_ctx_size,bits);
        if((crt_key!=NULL) && (crt_ctx!=NULL))
        {
            hrsa_private_key_crt_load_n(crt_key,n,n_length);
            if(key->e_length>0)
            {
                hrsa_private_key_crt_load_e(crt_key,key->e,key->e_length);
            }
            else
            {
                hrsa_private_key_crt_load_e(crt_key,h_one,sizeof(h_one));
            }
            if(key->d_length>0)
            {
                hrsa_private_key_crt_load_d(crt_key,key->d,key->d_length);
            }
            else
            {
                hrsa_private_key_crt_load_d(crt_key,h_one,sizeof(h_one));
            }
            hrsa_private_key_crt_load_p(crt_key,key->p,key->p_length);
            hrsa_private_key_crt_load_q(crt_key,key->q,key->q_length);
            hrsa_private_key_crt_load_dp(crt_key,key->dp,key->dp_length);
            hrsa_private_key_crt_load_dq(crt_key,key->dq,key->dq_length);
            hrsa_private_key_crt_load_qinv(crt_key,key->qinv,key->qinv_length);
            if(hrsa_private_key_crt_is_ok(crt_key))
            {
                ok=hrsa_encipher_crt(crt_ctx,output,input,crt_key);
            }
        }
    }
    else
    {
        if(key->d_length==0)
        {
            hsecure_zero(scratch,scratch_size);
            return false;
        }
        size_t private_size=hrsa_private_key_size(bits);
        size_t ctx_size=hrsa_context_size(bits);
        size_t ctx_offset=0;
        if((private_size==0) || (ctx_size==0)
                || !hpss_dynamic_align_up(private_size,align,&ctx_offset)
                || (ctx_offset>scratch_size) || (ctx_size>(scratch_size-ctx_offset)))
        {
            hsecure_zero(scratch,scratch_size);
            return false;
        }
        hrsa_private_key_t *private_key=hrsa_private_key_init(scratch,private_size,bits);
        hrsa_context_t *rsa_ctx=hrsa_context_init(scratch+ctx_offset,ctx_size,bits);
        if((private_key!=NULL) && (rsa_ctx!=NULL))
        {
            hrsa_private_key_load_n(private_key,n,n_length);
            hrsa_private_key_load_d(private_key,key->d,key->d_length);
            ok=hrsa_encipher(rsa_ctx,output,input,private_key);
        }
    }
    hsecure_zero(scratch,scratch_size);
    return ok;
}

static bool hpss_dynamic_sign_with_salt_core(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    size_t capacity=*signature_length;
    *signature_length=0;
    if(!hpss_dynamic_context_is_valid(ctx) || (key==NULL) || (signature==NULL))
    {
        return false;
    }
    size_t hash_length=hpss_hash_length(hash);
    size_t mgf1_length=hpss_hash_length(mgf1_hash);
    if((hash_length==0) || (mgf1_length==0))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    const uint8_t *n=NULL;
    size_t n_length=0;
    size_t key_bytes=0;
    if(!hpss_dynamic_key_modulus(key,&n,&n_length,&key_bytes) || (key_bytes!=ctx->key_bytes))
    {
        return false;
    }
    if(!hpss_rsa_modulus_policy_check(n,n_length,NULL,NULL))
    {
        return false;
    }
    if(capacity<key_bytes)
    {
        return false;
    }
    if((salt_length>0) && (salt==NULL))
    {
        return false;
    }
    hpss_dynamic_private_view_t key_view;
    if(!hpss_dynamic_private_view_build(key,key_bytes,&key_view))
    {
        return false;
    }
    size_t mod_bits=hpss_modulus_bits(n,n_length);
    if(mod_bits<=1)
    {
        return false;
    }
    size_t em_bits=mod_bits-1;
    if(em_bits>(SIZE_MAX-7))
    {
        return false;
    }
    size_t em_length=(em_bits+7)/8;
    if((em_length==0) || (em_length>key_bytes))
    {
        return false;
    }
    size_t padding=key_bytes-em_length;
    uint8_t *mhash=hpss_dynamic_context_mhash(ctx);
    uint8_t *em=hpss_dynamic_context_em(ctx);
    if((mhash==NULL) || (em==NULL))
    {
        return false;
    }
    if(!hpss_digest(hash,message,message_length,mhash))
    {
        return false;
    }
    if(padding>0)
    {
        memset(em,0,padding);
    }
    if(!hpss_dynamic_emsa_pss_encode_core(ctx,hash,mgf1_hash,mhash,hash_length,em_bits,salt,salt_length,&em[padding],em_length))
    {
        return false;
    }
    if(!hpss_dynamic_rsa_private(ctx,key_bytes,&key_view,n,n_length,em,signature))
    {
        hsecure_zero(signature,key_bytes);
        return false;
    }
    *signature_length=key_bytes;
    return true;
}

bool hpss_dynamic_sign_with_salt_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    return hpss_dynamic_sign_with_salt_core(ctx,hash,mgf1_hash,message,message_length,key,salt,salt_length,signature,signature_length);
}

bool hpss_dynamic_sign_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    size_t capacity=*signature_length;
    *signature_length=0;
    if(!hpss_dynamic_context_is_valid(ctx) || (key==NULL) || (signature==NULL))
    {
        return false;
    }
    size_t hash_length=hpss_hash_length(hash);
    if(hash_length==0)
    {
        return false;
    }
    size_t bits=hpss_dynamic_key_bits(key);
    if((bits==0) || (bits/8!=ctx->key_bytes))
    {
        return false;
    }
    size_t key_bytes=bits/8;
    uint8_t salt[HPSS_MAX_HASH_BYTES];
    if(hgetrandom(salt,hash_length,0)!=(hgetrandom_ssize_t)hash_length)
    {
        hsecure_zero(salt,sizeof(salt));
        if(capacity>=key_bytes)
        {
            hsecure_zero(signature,key_bytes);
        }
        return false;
    }
    *signature_length=capacity;
    bool ok=hpss_dynamic_sign_with_salt_core(ctx,hash,mgf1_hash,message,message_length,key,salt,hash_length,signature,signature_length);
    hsecure_zero(salt,sizeof(salt));
    return ok;
}

static bool hpss_dynamic_verify_core_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *signature,size_t signature_length,size_t expected_salt_length,bool enforce_salt_length)
{
    if(!hpss_dynamic_context_is_valid(ctx) || (key==NULL) || (signature==NULL))
    {
        return false;
    }
    size_t hash_length=hpss_hash_length(hash);
    size_t mgf1_length=hpss_hash_length(mgf1_hash);
    if((hash_length==0) || (mgf1_length==0))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    const uint8_t *n=NULL;
    size_t n_length=0;
    size_t key_bytes=0;
    if(!hpss_dynamic_key_modulus(key,&n,&n_length,&key_bytes) || (key_bytes!=ctx->key_bytes))
    {
        return false;
    }
    if(!hpss_rsa_modulus_policy_check(n,n_length,NULL,NULL))
    {
        return false;
    }
    const uint8_t *e=NULL;
    size_t e_length=0;
    if(!hpss_dynamic_field_normalize(key->e,key->e_length,key_bytes,&e,&e_length)
            || (e_length==0)
            || !hpss_rsa_public_exponent_policy_check(e,e_length,key_bytes)
            || (signature_length!=key_bytes))
    {
        return false;
    }
    size_t mod_bits=hpss_modulus_bits(n,n_length);
    if(mod_bits<=1)
    {
        return false;
    }
    size_t em_bits=mod_bits-1;
    if(em_bits>(SIZE_MAX-7))
    {
        return false;
    }
    size_t em_length=(em_bits+7)/8;
    if((em_length==0) || (em_length>key_bytes))
    {
        return false;
    }
    size_t padding=key_bytes-em_length;
    uint8_t *mhash=hpss_dynamic_context_mhash(ctx);
    uint8_t *em=hpss_dynamic_context_em(ctx);
    if((mhash==NULL) || (em==NULL))
    {
        return false;
    }
    if(!hpss_digest(hash,message,message_length,mhash))
    {
        return false;
    }
    if(!hpss_dynamic_rsa_public(ctx,key_bytes,n,n_length,e,e_length,signature,em))
    {
        return false;
    }
    for(size_t i=0; i<padding; i++)
    {
        if(em[i]!=0)
        {
            return false;
        }
    }
    return hpss_dynamic_emsa_pss_verify_core(ctx,hash,mgf1_hash,mhash,hash_length,em_bits,&em[padding],em_length,expected_salt_length,enforce_salt_length);
}

bool hpss_dynamic_verify_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *signature,size_t signature_length)
{
    return hpss_dynamic_verify_core_ex(ctx,hash,mgf1_hash,message,message_length,key,signature,signature_length,0,false);
}

bool hpss_dynamic_verify_with_salt_length_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *signature,size_t signature_length,size_t salt_length)
{
    return hpss_dynamic_verify_core_ex(ctx,hash,mgf1_hash,message,message_length,key,signature,signature_length,salt_length,true);
}
