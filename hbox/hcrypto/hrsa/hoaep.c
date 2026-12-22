/***************************************************************
 * Name:      hoaep.c
 * Purpose:   实现RSAES-OAEP接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hoaep.h"
#include "../hsecurezero.h"
#include "../hconstanttime.h"
#include "../hsha.h"
#include "../../hdefaults.h"

size_t hrsa_oaep_hash_length(hrsa_oaep_hash_t hash)
{
    switch(hash)
    {
    case HRSA_OAEP_HASH_SHA1:
        return 20;
    case HRSA_OAEP_HASH_SHA224:
        return 28;
    case HRSA_OAEP_HASH_SHA256:
        return 32;
    case HRSA_OAEP_HASH_SHA384:
        return 48;
    case HRSA_OAEP_HASH_SHA512:
        return 64;
    default:
        break;
    }
    return 0;
}

static bool hoaep_digest(hrsa_oaep_hash_t hash,const uint8_t *input,size_t length,uint8_t *output)
{
    uint8_t dummy=0;
    if(input==NULL)
    {
        if(length!=0)
        {
            return false;
        }
        input=&dummy;
    }
    switch(hash)
    {
    case HRSA_OAEP_HASH_SHA1:
    {
        hsha1_sha_t value;
        if(hsha1_sha(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HRSA_OAEP_HASH_SHA224:
    {
        hsha2_sha224_t value;
        if(hsha2_sha224(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HRSA_OAEP_HASH_SHA256:
    {
        hsha2_sha256_t value;
        if(hsha2_sha256(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HRSA_OAEP_HASH_SHA384:
    {
        hsha2_sha384_t value;
        if(hsha2_sha384(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HRSA_OAEP_HASH_SHA512:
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

static bool hoaep_mgf1(hrsa_oaep_hash_t hash,const uint8_t *seed,size_t seed_length,uint8_t *mask,size_t mask_length)
{
    uint8_t buffer[HRSA_OAEP_MAX_KEY_BYTES+4];
    uint8_t digest[HRSA_OAEP_MAX_HASH_BYTES];
    size_t hash_length=hrsa_oaep_hash_length(hash);
    if((hash_length==0) || (seed==NULL) || (seed_length>HRSA_OAEP_MAX_KEY_BYTES) || (mask==NULL))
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
        if(!hoaep_digest(hash,buffer,seed_length+4,digest))
        {
            hsecure_zero(buffer,sizeof(buffer));
            hsecure_zero(digest,sizeof(digest));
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
    hsecure_zero(buffer,sizeof(buffer));
    hsecure_zero(digest,sizeof(digest));
    return true;
}

/*
 * 获取密钥字段(跳过前导0),并检查长度不超过大数类型容量。
 */
static bool hoaep_key_field(const uint8_t *field,size_t field_length,size_t max_length,const uint8_t **value,size_t *value_length)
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

static bool hoaep_rsa_public(hrsa_oaep_context_t *ctx,size_t bits,const hrsa_key_t *key,const uint8_t *input,uint8_t *output)
{
    size_t key_bytes=bits/8;
    const uint8_t *n=NULL;
    const uint8_t *e=NULL;
    size_t n_length=0;
    size_t e_length=0;
    if(!hoaep_key_field(key->n,key->n_length,key_bytes,&n,&n_length)
            || !hoaep_key_field(key->e,key->e_length,key_bytes,&e,&e_length)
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

static bool hoaep_rsa_private(hrsa_oaep_context_t *ctx,size_t bits,const hrsa_key_t *key,const uint8_t *input,uint8_t *output)
{
    size_t key_bytes=bits/8;
    const uint8_t *n=NULL;
    const uint8_t *d=NULL;
    size_t n_length=0;
    size_t d_length=0;
    if(!hoaep_key_field(key->n,key->n_length,key_bytes,&n,&n_length)
            || !hoaep_key_field(key->d,key->d_length,key_bytes,&d,&d_length)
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

static bool hoaep_encrypt_core(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,hrsa_oaep_hash_t mgf_hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,const uint8_t *seed,size_t seed_length,uint8_t *ciphertext,size_t *ciphertext_length)
{
    bool ret=false;
    uint8_t em[HRSA_OAEP_MAX_KEY_BYTES];
    uint8_t mask[HRSA_OAEP_MAX_KEY_BYTES];
    uint8_t seed_mask[HRSA_OAEP_MAX_HASH_BYTES];

    size_t hash_length=hrsa_oaep_hash_length(hash);
    size_t mgf_hash_length=hrsa_oaep_hash_length(mgf_hash);
    size_t bits=hrsa_key_bits(key);

    if((ctx==NULL) || (hash_length==0) || (mgf_hash_length==0) || (bits==0) || (key==NULL) || (seed==NULL) || (seed_length!=hash_length)
            || (ciphertext==NULL) || (ciphertext_length==NULL))
    {
        goto done;
    }
    if(!hrsa_key_public_is_ok(key))
    {
        goto done;
    }
    if((label_length>0) && (label==NULL))
    {
        goto done;
    }
    if((message_length>0) && (message==NULL))
    {
        goto done;
    }
    size_t key_bytes=bits/8;
    if(key_bytes<2*hash_length+2)
    {
        goto done;
    }
    if(message_length>key_bytes-2*hash_length-2)
    {
        goto done;
    }
    if(*ciphertext_length<key_bytes)
    {
        goto done;
    }

    size_t db_length=key_bytes-hash_length-1;
    if(!hoaep_digest(hash,label,label_length,ctx->lhash))
    {
        goto done;
    }

    memcpy(ctx->db,ctx->lhash,hash_length);
    size_t ps_length=db_length-hash_length-message_length-1;
    memset(&ctx->db[hash_length],0,ps_length);
    ctx->db[hash_length+ps_length]=0x01;
    if(message_length>0)
    {
        memcpy(&ctx->db[hash_length+ps_length+1],message,message_length);
    }

    em[0]=0;
    memcpy(&em[1],seed,hash_length);
    if(!hoaep_mgf1(mgf_hash,seed,hash_length,mask,db_length))
    {
        goto done;
    }
    for(size_t i=0; i<db_length; i++)
    {
        em[1+hash_length+i]=ctx->db[i]^mask[i];
    }
    if(!hoaep_mgf1(mgf_hash,&em[1+hash_length],db_length,seed_mask,hash_length))
    {
        goto done;
    }
    for(size_t i=0; i<hash_length; i++)
    {
        em[1+i]^=seed_mask[i];
    }

    if(!hoaep_rsa_public(ctx,bits,key,em,ciphertext))
    {
        goto done;
    }
    *ciphertext_length=key_bytes;
    ret=true;

done:
    if(!ret && (ciphertext_length!=NULL))
    {
        *ciphertext_length=0;
    }
    hsecure_zero(em,sizeof(em));
    hsecure_zero(mask,sizeof(mask));
    hsecure_zero(seed_mask,sizeof(seed_mask));
    if(ctx!=NULL)
    {
        hsecure_zero(ctx->db,sizeof(ctx->db));
        hsecure_zero(ctx->lhash,sizeof(ctx->lhash));
    }
    return ret;
}

bool hrsa_oaep_encrypt_with_seed_ex(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,hrsa_oaep_hash_t mgf_hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,const uint8_t *seed,size_t seed_length,uint8_t *ciphertext,size_t *ciphertext_length)
{
    return hoaep_encrypt_core(ctx,hash,mgf_hash,label,label_length,message,message_length,key,seed,seed_length,ciphertext,ciphertext_length);
}

bool hrsa_oaep_encrypt_with_seed(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,const uint8_t *seed,size_t seed_length,uint8_t *ciphertext,size_t *ciphertext_length)
{
    return hrsa_oaep_encrypt_with_seed_ex(ctx,hash,hash,label,label_length,message,message_length,key,seed,seed_length,ciphertext,ciphertext_length);
}

bool hrsa_oaep_encrypt_ex(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,hrsa_oaep_hash_t mgf_hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,uint8_t *ciphertext,size_t *ciphertext_length)
{
    uint8_t seed[HRSA_OAEP_MAX_HASH_BYTES];
    size_t hash_length=hrsa_oaep_hash_length(hash);
    if((hash_length==0) || (hrsa_oaep_hash_length(mgf_hash)==0))
    {
        return false;
    }
    if(hgetrandom(seed,hash_length,0)!=(hgetrandom_ssize_t)hash_length)
    {
        hsecure_zero(seed,sizeof(seed));
        return false;
    }
    bool ret=hrsa_oaep_encrypt_with_seed_ex(ctx,hash,mgf_hash,label,label_length,message,message_length,key,seed,hash_length,ciphertext,ciphertext_length);
    hsecure_zero(seed,sizeof(seed));
    return ret;
}

bool hrsa_oaep_encrypt(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,uint8_t *ciphertext,size_t *ciphertext_length)
{
    return hrsa_oaep_encrypt_ex(ctx,hash,hash,label,label_length,message,message_length,key,ciphertext,ciphertext_length);
}

/*
 * 常量时间判断字节是否为0(返回0或1)。
 */
static uint8_t hoaep_ct_is_zero(uint8_t value)
{
    uint32_t v=value;
    return (uint8_t)(((v-1u)>>31)&1u);
}

static uint8_t hoaep_ct_is_one(uint8_t value)
{
    return hoaep_ct_is_zero((uint8_t)(value^1u));
}

bool hrsa_oaep_decrypt_ex(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,hrsa_oaep_hash_t mgf_hash,const uint8_t *label,size_t label_length,const uint8_t *ciphertext,size_t ciphertext_length,const hrsa_key_t *key,uint8_t *message,size_t *message_length)
{
    bool ret=false;
    uint8_t em[HRSA_OAEP_MAX_KEY_BYTES];
    uint8_t seed[HRSA_OAEP_MAX_HASH_BYTES];
    uint8_t mask[HRSA_OAEP_MAX_KEY_BYTES];

    size_t hash_length=hrsa_oaep_hash_length(hash);
    size_t mgf_hash_length=hrsa_oaep_hash_length(mgf_hash);
    size_t bits=hrsa_key_bits(key);

    if((ctx==NULL) || (hash_length==0) || (mgf_hash_length==0) || (bits==0) || (key==NULL) || (ciphertext==NULL) || (message_length==NULL))
    {
        goto done;
    }
    if(!hrsa_key_private_is_ok(key))
    {
        goto done;
    }
    if((label_length>0) && (label==NULL))
    {
        goto done;
    }
    size_t key_bytes=bits/8;
    if(key_bytes<2*hash_length+2)
    {
        goto done;
    }
    if(ciphertext_length!=key_bytes)
    {
        goto done;
    }

    size_t db_length=key_bytes-hash_length-1;
    if(!hoaep_rsa_private(ctx,bits,key,ciphertext,em))
    {
        if((message!=NULL) && (*message_length>0))
        {
            size_t zero_length=(*message_length<key_bytes)?(*message_length):key_bytes;
            hsecure_zero(message,zero_length);
        }
        goto done;
    }

    uint8_t bad=hoaep_ct_is_zero(em[0])^1u;

    if(!hoaep_mgf1(mgf_hash,&em[1+hash_length],db_length,mask,hash_length))
    {
        goto done;
    }
    for(size_t i=0; i<hash_length; i++)
    {
        seed[i]=em[1+i]^mask[i];
    }
    if(!hoaep_mgf1(mgf_hash,seed,hash_length,mask,db_length))
    {
        goto done;
    }
    for(size_t i=0; i<db_length; i++)
    {
        ctx->db[i]=em[1+hash_length+i]^mask[i];
    }

    if(!hoaep_digest(hash,label,label_length,ctx->lhash))
    {
        goto done;
    }
    bad|=(uint8_t)hconstant_time_memcmp(ctx->db,ctx->lhash,hash_length);

    uint8_t found=0;
    uint8_t error=0;
    size_t delimiter=0;
    for(size_t i=hash_length; i<db_length; i++)
    {
        uint8_t value=ctx->db[i];
        uint8_t is_zero=hoaep_ct_is_zero(value);
        uint8_t is_one=hoaep_ct_is_one(value);
        uint8_t take=(uint8_t)((found^1u)&is_one);
        size_t select_mask=(size_t)0-(size_t)take;
        delimiter=(delimiter&~select_mask)|(i&select_mask);
        error|=(uint8_t)((found^1u)&(is_zero^1u)&(is_one^1u));
        found|=is_one;
    }
    error|=(uint8_t)(found^1u);
    bad|=error;

    size_t decoded_length=db_length-delimiter-1;
    size_t capacity=*message_length;
    if(bad!=0)
    {
        decoded_length=0;
    }
    else if((message==NULL) && (decoded_length>0))
    {
        bad=1;
        decoded_length=0;
    }

    if(bad!=0)
    {
        if((message!=NULL) && (capacity>0))
        {
            size_t zero_length=(capacity<db_length-hash_length-1)?capacity:(db_length-hash_length-1);
            hsecure_zero(message,zero_length);
        }
        *message_length=0;
        goto done;
    }

    if(decoded_length>capacity)
    {
        if((message!=NULL) && (capacity>0))
        {
            hsecure_zero(message,capacity);
        }
        *message_length=0;
        goto done;
    }

    if(decoded_length>0)
    {
        memcpy(message,&ctx->db[delimiter+1],decoded_length);
    }
    *message_length=decoded_length;
    ret=true;

done:
    if(!ret && (message_length!=NULL))
    {
        *message_length=0;
    }
    hsecure_zero(em,sizeof(em));
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(mask,sizeof(mask));
    if(ctx!=NULL)
    {
        hsecure_zero(ctx->db,sizeof(ctx->db));
        hsecure_zero(ctx->lhash,sizeof(ctx->lhash));
    }
    return ret;
}

bool hrsa_oaep_decrypt(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,const uint8_t *label,size_t label_length,const uint8_t *ciphertext,size_t ciphertext_length,const hrsa_key_t *key,uint8_t *message,size_t *message_length)
{
    return hrsa_oaep_decrypt_ex(ctx,hash,hash,label,label_length,ciphertext,ciphertext_length,key,message,message_length);
}
