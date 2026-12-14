/***************************************************************
 * Name:      hrsa_kem.c
 * Purpose:   实现RSA-KEM(RSASVE)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hrsa_kem.h"
#include "../hsecurezero.h"
#include "../../hdefaults.h"

#define HRSA_KEM_MAX_RETRY  (128)

static bool hrsa_kem_key_field(const uint8_t *field,size_t field_length,size_t max_length,const uint8_t **value,size_t *value_length)
{
    if((field==NULL) || (field_length==0) || (field_length>HRSA_KEY_MAX_BYTES) || (value==NULL) || (value_length==NULL))
    {
        return false;
    }
    size_t offset=0;
    while((offset<field_length) && (field[offset]==0))
    {
        offset++;
    }
    size_t length=field_length-offset;
    if((length==0) || (length>max_length))
    {
        return false;
    }
    *value=&field[offset];
    *value_length=length;
    return true;
}

static bool hrsa_kem_rsa_public(hrsa_kem_context_t *ctx,size_t bits,const hrsa_key_t *key,const uint8_t *input,uint8_t *output)
{
    size_t key_bytes=bits/8;
    const uint8_t *n=NULL;
    const uint8_t *e=NULL;
    size_t n_length=0;
    size_t e_length=0;
    if((ctx==NULL) || (key==NULL) || (input==NULL) || (output==NULL)
            || !hrsa_kem_key_field(key->n,key->n_length,key_bytes,&n,&n_length)
            || !hrsa_kem_key_field(key->e,key->e_length,key_bytes,&e,&e_length)
            || (n_length!=key_bytes))
    {
        return false;
    }
    switch(bits)
    {
    case 1024:
    {
        hrsa1024_public_key_t rsa_key;
        hrsa1024_public_key_load_n(&rsa_key,n,n_length);
        hrsa1024_public_key_load_e(&rsa_key,e,e_length);
        return hrsa1024_decipher(&ctx->rsa.rsa1024,output,input,&rsa_key);
    }
    case 2048:
    {
        hrsa2048_public_key_t rsa_key;
        hrsa2048_public_key_load_n(&rsa_key,n,n_length);
        hrsa2048_public_key_load_e(&rsa_key,e,e_length);
        return hrsa2048_decipher(&ctx->rsa.rsa2048,output,input,&rsa_key);
    }
    case 3072:
    {
        hrsa3072_public_key_t rsa_key;
        hrsa3072_public_key_load_n(&rsa_key,n,n_length);
        hrsa3072_public_key_load_e(&rsa_key,e,e_length);
        return hrsa3072_decipher(&ctx->rsa.rsa3072,output,input,&rsa_key);
    }
    case 4096:
    {
        hrsa4096_public_key_t rsa_key;
        hrsa4096_public_key_load_n(&rsa_key,n,n_length);
        hrsa4096_public_key_load_e(&rsa_key,e,e_length);
        return hrsa4096_decipher(&ctx->rsa.rsa4096,output,input,&rsa_key);
    }
    default:
        break;
    }
    return false;
}

static bool hrsa_kem_rsa_private(hrsa_kem_context_t *ctx,size_t bits,const hrsa_key_t *key,const uint8_t *input,uint8_t *output)
{
    size_t key_bytes=bits/8;
    const uint8_t *n=NULL;
    const uint8_t *d=NULL;
    size_t n_length=0;
    size_t d_length=0;
    if((ctx==NULL) || (key==NULL) || (input==NULL) || (output==NULL)
            || !hrsa_kem_key_field(key->n,key->n_length,key_bytes,&n,&n_length)
            || !hrsa_kem_key_field(key->d,key->d_length,key_bytes,&d,&d_length)
            || (n_length!=key_bytes))
    {
        return false;
    }
    switch(bits)
    {
    case 1024:
    {
        huint1024_t cipher;
        huint1024_t modulus;
        hrsa1024_private_key_t rsa_key;
        huint1024_load_be(&cipher,input,key_bytes);
        huint1024_load_be(&modulus,n,n_length);
        if(huint1024_compare(&cipher,&modulus)>=0)
        {
            return false;
        }
        hrsa1024_private_key_load_n(&rsa_key,n,n_length);
        hrsa1024_private_key_load_d(&rsa_key,d,d_length);
        bool ok=hrsa1024_encipher(&ctx->rsa.rsa1024,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 2048:
    {
        huint2048_t cipher;
        huint2048_t modulus;
        hrsa2048_private_key_t rsa_key;
        huint2048_load_be(&cipher,input,key_bytes);
        huint2048_load_be(&modulus,n,n_length);
        if(huint2048_compare(&cipher,&modulus)>=0)
        {
            return false;
        }
        hrsa2048_private_key_load_n(&rsa_key,n,n_length);
        hrsa2048_private_key_load_d(&rsa_key,d,d_length);
        bool ok=hrsa2048_encipher(&ctx->rsa.rsa2048,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 3072:
    {
        huint3072_t cipher;
        huint3072_t modulus;
        hrsa3072_private_key_t rsa_key;
        huint3072_load_be(&cipher,input,key_bytes);
        huint3072_load_be(&modulus,n,n_length);
        if(huint3072_compare(&cipher,&modulus)>=0)
        {
            return false;
        }
        hrsa3072_private_key_load_n(&rsa_key,n,n_length);
        hrsa3072_private_key_load_d(&rsa_key,d,d_length);
        bool ok=hrsa3072_encipher(&ctx->rsa.rsa3072,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 4096:
    {
        huint4096_t cipher;
        huint4096_t modulus;
        hrsa4096_private_key_t rsa_key;
        huint4096_load_be(&cipher,input,key_bytes);
        huint4096_load_be(&modulus,n,n_length);
        if(huint4096_compare(&cipher,&modulus)>=0)
        {
            return false;
        }
        hrsa4096_private_key_load_n(&rsa_key,n,n_length);
        hrsa4096_private_key_load_d(&rsa_key,d,d_length);
        bool ok=hrsa4096_encipher(&ctx->rsa.rsa4096,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    default:
        break;
    }
    return false;
}

static int hrsa_kem_compare(const uint8_t *left,const uint8_t *right,size_t length)
{
    for(size_t i=0; i<length; i++)
    {
        if(left[i]>right[i])
        {
            return 1;
        }
        if(left[i]<right[i])
        {
            return -1;
        }
    }
    return 0;
}

/*
 * 检查1<value<n-1。limit为n-1的nlen字节大端表示。
 */
static bool hrsa_kem_range_is_valid(const uint8_t *value,const uint8_t *limit,size_t length)
{
    uint8_t one[HRSA_KEM_MAX_KEY_BYTES];
    if((value==NULL) || (limit==NULL) || (length==0) || (length>sizeof(one)))
    {
        return false;
    }
    memset(one,0,sizeof(one));
    one[length-1]=1;
    return (hrsa_kem_compare(value,one,length)>0) && (hrsa_kem_compare(value,limit,length)<0);
}

static bool hrsa_kem_modulus_limit(const uint8_t *n,size_t length,uint8_t *limit)
{
    if((n==NULL) || (limit==NULL) || (length==0) || (length>HRSA_KEM_MAX_KEY_BYTES))
    {
        return false;
    }
    memcpy(limit,n,length);
    size_t offset=length;
    while(offset>0)
    {
        offset--;
        if(limit[offset]!=0)
        {
            limit[offset]--;
            return true;
        }
        limit[offset]=0xff;
    }
    return false;
}

bool hrsa_kem_encapsulate_with_secret(hrsa_kem_context_t *ctx,const hrsa_key_t *key,const uint8_t *z,size_t z_length,uint8_t *ciphertext,size_t *ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length)
{
    bool ret=false;
    uint8_t limit[HRSA_KEM_MAX_KEY_BYTES];
    const uint8_t *n=NULL;
    size_t n_length=0;
    size_t ciphertext_capacity=0;
    size_t secret_capacity=0;

    if(ciphertext_length==NULL || shared_secret_length==NULL)
    {
        return false;
    }
    ciphertext_capacity=*ciphertext_length;
    secret_capacity=*shared_secret_length;
    *ciphertext_length=0;
    *shared_secret_length=0;
    if((ctx==NULL) || (key==NULL) || (z==NULL) || (ciphertext==NULL) || (shared_secret==NULL))
    {
        goto done;
    }
    if(!hrsa_key_public_is_ok(key))
    {
        goto done;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=bits/8;
    if((bits==0) || (z_length!=key_bytes))
    {
        goto done;
    }
    if(ciphertext_capacity<key_bytes || secret_capacity<key_bytes)
    {
        goto done;
    }
    if(!hrsa_kem_key_field(key->n,key->n_length,key_bytes,&n,&n_length) || (n_length!=key_bytes))
    {
        goto done;
    }
    if(!hrsa_kem_modulus_limit(n,n_length,limit))
    {
        goto done;
    }
    if(!hrsa_kem_range_is_valid(z,limit,key_bytes))
    {
        goto done;
    }
    if(!hrsa_kem_rsa_public(ctx,bits,key,z,ciphertext))
    {
        goto done;
    }
    memcpy(shared_secret,z,key_bytes);
    *ciphertext_length=key_bytes;
    *shared_secret_length=key_bytes;
    ret=true;

done:
    if(!ret)
    {
        if((ciphertext!=NULL) && (ciphertext_capacity>0))
        {
            hsecure_zero(ciphertext,ciphertext_capacity);
        }
        if((shared_secret!=NULL) && (secret_capacity>0))
        {
            hsecure_zero(shared_secret,secret_capacity);
        }
        *ciphertext_length=0;
        *shared_secret_length=0;
    }
    hsecure_zero(limit,sizeof(limit));
    return ret;
}

bool hrsa_kem_encapsulate(hrsa_kem_context_t *ctx,const hrsa_key_t *key,uint8_t *ciphertext,size_t *ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length)
{
    bool ret=false;
    uint8_t z[HRSA_KEM_MAX_KEY_BYTES];
    uint8_t limit[HRSA_KEM_MAX_KEY_BYTES];
    const uint8_t *n=NULL;
    size_t n_length=0;

    if(ciphertext_length==NULL || shared_secret_length==NULL)
    {
        return false;
    }
    size_t ciphertext_capacity=*ciphertext_length;
    size_t secret_capacity=*shared_secret_length;
    *ciphertext_length=0;
    *shared_secret_length=0;
    if((ctx==NULL) || (key==NULL) || (ciphertext==NULL) || (shared_secret==NULL))
    {
        return false;
    }
    if(!hrsa_key_public_is_ok(key))
    {
        return false;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=bits/8;
    if(bits==0)
    {
        return false;
    }
    if(!hrsa_kem_key_field(key->n,key->n_length,key_bytes,&n,&n_length) || (n_length!=key_bytes))
    {
        return false;
    }
    if(!hrsa_kem_modulus_limit(n,n_length,limit))
    {
        return false;
    }
    for(size_t retry=0; retry<HRSA_KEM_MAX_RETRY; retry++)
    {
        if(hgetrandom(z,key_bytes,0)!=(hgetrandom_ssize_t)key_bytes)
        {
            break;
        }
        if(!hrsa_kem_range_is_valid(z,limit,key_bytes))
        {
            continue;
        }
        *ciphertext_length=ciphertext_capacity;
        *shared_secret_length=secret_capacity;
        ret=hrsa_kem_encapsulate_with_secret(ctx,key,z,key_bytes,ciphertext,ciphertext_length,shared_secret,shared_secret_length);
        break;
    }
    if(!ret)
    {
        *ciphertext_length=0;
        *shared_secret_length=0;
        if(ciphertext_capacity>0)
        {
            hsecure_zero(ciphertext,ciphertext_capacity);
        }
        if(secret_capacity>0)
        {
            hsecure_zero(shared_secret,secret_capacity);
        }
    }
    hsecure_zero(z,sizeof(z));
    hsecure_zero(limit,sizeof(limit));
    return ret;
}

bool hrsa_kem_decapsulate(hrsa_kem_context_t *ctx,const hrsa_key_t *key,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length)
{
    bool ret=false;
    uint8_t limit[HRSA_KEM_MAX_KEY_BYTES];
    const uint8_t *n=NULL;
    size_t n_length=0;
    size_t secret_capacity=0;

    if(shared_secret_length==NULL)
    {
        return false;
    }
    secret_capacity=*shared_secret_length;
    *shared_secret_length=0;
    if((ctx==NULL) || (key==NULL) || (ciphertext==NULL) || (shared_secret==NULL))
    {
        goto done;
    }
    if(!hrsa_key_private_is_ok(key))
    {
        goto done;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=bits/8;
    if((bits==0) || (ciphertext_length!=key_bytes))
    {
        goto done;
    }
    if(secret_capacity<key_bytes)
    {
        goto done;
    }
    if(!hrsa_kem_key_field(key->n,key->n_length,key_bytes,&n,&n_length) || (n_length!=key_bytes))
    {
        goto done;
    }
    if(!hrsa_kem_modulus_limit(n,n_length,limit))
    {
        goto done;
    }
    if(!hrsa_kem_range_is_valid(ciphertext,limit,key_bytes))
    {
        goto done;
    }
    if(!hrsa_kem_rsa_private(ctx,bits,key,ciphertext,shared_secret))
    {
        goto done;
    }
    *shared_secret_length=key_bytes;
    ret=true;

done:
    if(!ret)
    {
        if((shared_secret!=NULL) && (secret_capacity>0))
        {
            hsecure_zero(shared_secret,secret_capacity);
        }
        *shared_secret_length=0;
    }
    hsecure_zero(limit,sizeof(limit));
    return ret;
}
