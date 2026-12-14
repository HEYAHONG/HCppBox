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
    if(em_length != ((em_bits+7)/8))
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
    if(em_length != ((em_bits+7)/8))
    {
        return false;
    }
    if(em_length < hash_length+2)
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

static bool hpss_rsa_private(hpss_context_t *ctx,size_t bits,const hpss_key_t *key,const uint8_t *input,uint8_t *output)
{
    bool use_crt=(key->p_length>0) && (key->q_length>0) && (key->dp_length>0)
                 && (key->dq_length>0) && (key->qinv_length>0);
    if(use_crt)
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

static bool hpss_rsa_public(hpss_context_t *ctx,size_t bits,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *input,uint8_t *output)
{
    switch(bits)
    {
    case 1024:
    {
        hrsa1024_public_key_t key;
        hrsa1024_context_t *rsa_ctx=&ctx->rsa.rsa1024;
        hrsa1024_public_key_load_n(&key,n,n_length);
        hrsa1024_public_key_load_e(&key,e,e_length);
        return hrsa1024_decipher(rsa_ctx,output,input,&key);
    }
    case 2048:
    {
        hrsa2048_public_key_t key;
        hrsa2048_context_t *rsa_ctx=&ctx->rsa.rsa2048;
        hrsa2048_public_key_load_n(&key,n,n_length);
        hrsa2048_public_key_load_e(&key,e,e_length);
        return hrsa2048_decipher(rsa_ctx,output,input,&key);
    }
    case 3072:
    {
        hrsa3072_public_key_t key;
        hrsa3072_context_t *rsa_ctx=&ctx->rsa.rsa3072;
        hrsa3072_public_key_load_n(&key,n,n_length);
        hrsa3072_public_key_load_e(&key,e,e_length);
        return hrsa3072_decipher(rsa_ctx,output,input,&key);
    }
    case 4096:
    {
        hrsa4096_public_key_t key;
        hrsa4096_context_t *rsa_ctx=&ctx->rsa.rsa4096;
        hrsa4096_public_key_load_n(&key,n,n_length);
        hrsa4096_public_key_load_e(&key,e,e_length);
        return hrsa4096_decipher(rsa_ctx,output,input,&key);
    }
    default:
        break;
    }
    return false;
}

static bool hpss_sign_with_salt_core(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    size_t hash_length=hpss_hash_length(hash);
    size_t bits=hpss_key_bits(key);

    if(signature_length==NULL)
    {
        return false;
    }
    size_t capacity=*signature_length;
    *signature_length=0;
    if((ctx==NULL) || (hash_length==0) || (bits==0) || (key->d_length==0) || (signature==NULL))
    {
        return false;
    }
    size_t key_bytes=bits/8;
    if(capacity<key_bytes)
    {
        return false;
    }
    if(!hpss_digest(hash,message,message_length,ctx->mhash))
    {
        return false;
    }
    if(!hpss_emsa_pss_encode_core(ctx,hash,mgf1_hash,ctx->mhash,hash_length,bits-1,salt,salt_length,ctx->em,key_bytes))
    {
        return false;
    }
    if(!hpss_rsa_private(ctx,bits,key,ctx->em,signature))
    {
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
    size_t key_bytes=hpss_key_bits(key)/8;
    if((ctx==NULL) || (hash_length==0))
    {
        return false;
    }
    if(hgetrandom(salt,hash_length,0) != (hgetrandom_ssize_t)hash_length)
    {
        hsecure_zero(salt,sizeof(salt));
        if(signature_length!=NULL)
        {
            *signature_length=0;
        }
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
    size_t bits=hpss_key_bits(key);

    if((ctx==NULL) || (hash_length==0) || (bits==0) || (key->e_length==0) || (signature==NULL))
    {
        return false;
    }
    if(signature_length != bits/8)
    {
        return false;
    }
    if(!hpss_digest(hash,message,message_length,ctx->mhash))
    {
        return false;
    }
    if(!hpss_rsa_public(ctx,bits,key->n,key->n_length,key->e,key->e_length,signature,ctx->em))
    {
        return false;
    }
    return hpss_emsa_pss_verify_core(ctx,hash,mgf1_hash,ctx->mhash,hash_length,bits-1,ctx->em,bits/8,expected_salt_length,enforce_salt_length);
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
