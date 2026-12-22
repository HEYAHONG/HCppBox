/***************************************************************
 * Name:      hpkcs7_encrypt.c
 * Purpose:   实现hpkcs7 EnvelopedData/AuthEnvelopedData/EncryptedData加解密
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpkcs7_internal.h"
#include "../haes.h"
#include "../haead.h"
#include "../hccm.h"
#include "../hchacha20.h"
#include "../hrsa.h"
#include "../hrsa/hpkcs1.h"
#include "../hrsa/hoaep.h"
#include "../hrsa/hrsa_kem.h"
#include "../hecdsa.h"
#include "../hx25519.h"
#include "../hx448.h"
#include "../hsm2.h"
#include "../hdh.h"
#include "../hgost.h"
#include "../hhpke.h"
#include "../hecdh.h"
#include "../hx963kdf.h"
#include "../hkdf.h"
#include "../hmlkem.h"
#include "../hx942kdf.h"
#include "../hpbkdf2.h"
#include "../hx509/hx509.h"
#include "../hx509/hx509_hsm.h"
#include "../hasn1/hasn1_file_pem.h"
#include "../hconstanttime.h"

typedef struct
{
    uint8_t *data;
    size_t length;
    uint8_t tag[16];
    size_t tag_length;
} hpkcs7_cipher_output_t;

static void hpkcs7_cipher_output_init(hpkcs7_cipher_output_t *output)
{
    if(output==NULL)
    {
        return;
    }
    memset(output,0,sizeof(*output));
}

static void hpkcs7_cipher_output_free(hpkcs7_cipher_output_t *output)
{
    if(output==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&output->data,&output->length);
    hsecure_zero(output->tag,sizeof(output->tag));
    output->tag_length=0;
}

static bool hpkcs7_random_bytes(uint8_t *buffer,size_t length)
{
    if((buffer==NULL) && (length>0))
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        hgetrandom_ssize_t result=hgetrandom(buffer+offset,length-offset,0);
        if(result<=0)
        {
            return false;
        }
        offset+=(size_t)result;
    }
    return true;
}

static bool hpkcs7_is_zero_bytes(const uint8_t *data,size_t length)
{
    uint8_t acc=0;
    for(size_t i=0; i<length; i++)
    {
        acc=(uint8_t)(acc|data[i]);
    }
    return acc==0;
}

static bool hpkcs7_mgf_hash_from_digest(hx509_digest_algorithm_t digest,hhsm_hash_algorithm_t *hash)
{
    if(hash==NULL)
    {
        return false;
    }
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA1: *hash=HHSM_HASH_SHA1; return true;
    case HX509_DIGEST_ALGORITHM_SHA224: *hash=HHSM_HASH_SHA224; return true;
    case HX509_DIGEST_ALGORITHM_SHA256: *hash=HHSM_HASH_SHA256; return true;
    case HX509_DIGEST_ALGORITHM_SHA384: *hash=HHSM_HASH_SHA384; return true;
    case HX509_DIGEST_ALGORITHM_SHA512: *hash=HHSM_HASH_SHA512; return true;
    default: return false;
    }
}

static bool hpkcs7_oaep_hash_from_digest(hx509_digest_algorithm_t digest,hrsa_oaep_hash_t *hash)
{
    if(hash==NULL)
    {
        return false;
    }
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA1: *hash=HRSA_OAEP_HASH_SHA1; return true;
    case HX509_DIGEST_ALGORITHM_SHA224: *hash=HRSA_OAEP_HASH_SHA224; return true;
    case HX509_DIGEST_ALGORITHM_SHA256: *hash=HRSA_OAEP_HASH_SHA256; return true;
    case HX509_DIGEST_ALGORITHM_SHA384: *hash=HRSA_OAEP_HASH_SHA384; return true;
    case HX509_DIGEST_ALGORITHM_SHA512: *hash=HRSA_OAEP_HASH_SHA512; return true;
    default: return false;
    }
}

static bool hpkcs7_hkdf_hash_from_digest(hx509_digest_algorithm_t digest,hhkdf_hash_t *hash)
{
    if(hash==NULL)
    {
        return false;
    }
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA1: *hash=HHKDF_HASH_SHA1; return true;
    case HX509_DIGEST_ALGORITHM_SHA224: *hash=HHKDF_HASH_SHA224; return true;
    case HX509_DIGEST_ALGORITHM_SHA256: *hash=HHKDF_HASH_SHA256; return true;
    case HX509_DIGEST_ALGORITHM_SHA384: *hash=HHKDF_HASH_SHA384; return true;
    case HX509_DIGEST_ALGORITHM_SHA512: *hash=HHKDF_HASH_SHA512; return true;
    default: return false;
    }
}

static hpkcs7_status_t hpkcs7_digest_weak_check(hx509_digest_algorithm_t digest,bool allow_weak)
{
    if(hpkcs7_internal_digest_is_weak(digest) && !allow_weak)
    {
        return HPKCS7_ERROR_WEAK_ALGORITHM;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_cbc_encrypt(const uint8_t *key,size_t key_length,const uint8_t *iv,const uint8_t *content,size_t content_length,hpkcs7_cipher_output_t *output,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (iv==NULL) || (output==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((content==NULL) && (content_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((key_length!=16U) && (key_length!=24U) && (key_length!=32U))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    size_t padding=16U-(content_length%16U);
    size_t total=0;
    if(!hpkcs7_size_add(content_length,padding,&total) || (total>limits->max_content_length) || (total>limits->max_input_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *ciphertext=(uint8_t *)hmalloc(total);
    if(ciphertext==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(ciphertext,0,total);
    if(content_length>0)
    {
        memcpy(ciphertext,content,content_length);
    }
    memset(ciphertext+content_length,(int)padding,padding);
    haes_key_t aes_key;
    memset(&aes_key,0,sizeof(aes_key));
    if(haes_set_encrypt_key(key,(int)(key_length*8U),&aes_key)!=0)
    {
        hsecure_zero(&aes_key,sizeof(aes_key));
        hsecure_zero(ciphertext,total);
        hfree(ciphertext);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t state[16];
    memcpy(state,iv,16);
    haes_cbc_encrypt(ciphertext,ciphertext,total,&aes_key,state,true);
    hsecure_zero(&aes_key,sizeof(aes_key));
    hsecure_zero(state,sizeof(state));
    output->data=ciphertext;
    output->length=total;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_cbc_decrypt(const uint8_t *key,size_t key_length,const uint8_t *iv,const uint8_t *ciphertext,size_t ciphertext_length,hpkcs7_cipher_output_t *output,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (iv==NULL) || (output==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((ciphertext==NULL) && (ciphertext_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((key_length!=16U) && (key_length!=24U) && (key_length!=32U))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if((ciphertext_length==0) || ((ciphertext_length%16U)!=0))
    {
        return HPKCS7_ERROR_DECRYPTION_FAILED;
    }
    if(ciphertext_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *plaintext=(uint8_t *)hmalloc(ciphertext_length);
    if(plaintext==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    haes_key_t aes_key;
    memset(&aes_key,0,sizeof(aes_key));
    if(haes_set_decrypt_key(key,(int)(key_length*8U),&aes_key)!=0)
    {
        hsecure_zero(&aes_key,sizeof(aes_key));
        hsecure_zero(plaintext,ciphertext_length);
        hfree(plaintext);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t state[16];
    memcpy(state,iv,16);
    haes_cbc_encrypt(ciphertext,plaintext,ciphertext_length,&aes_key,state,false);
    hsecure_zero(&aes_key,sizeof(aes_key));
    hsecure_zero(state,sizeof(state));
    uint8_t padding=plaintext[ciphertext_length-1];
    uint8_t invalid=(uint8_t)((padding==0U)||(padding>16U)||((size_t)padding>ciphertext_length));
    uint8_t diff=0;
    for(size_t i=0; i<16U; i++)
    {
        uint8_t in_padding=(uint8_t)(((size_t)i < (size_t)padding)?0xFFu:0x00u);
        diff=(uint8_t)(diff|((uint8_t)(plaintext[ciphertext_length-1U-i]^padding)&in_padding));
    }
    if((invalid!=0) || (diff!=0))
    {
        hsecure_zero(plaintext,ciphertext_length);
        hfree(plaintext);
        return HPKCS7_ERROR_DECRYPTION_FAILED;
    }
    size_t plaintext_length=ciphertext_length-(size_t)padding;
    if(plaintext_length>0)
    {
        uint8_t *result=(uint8_t *)hmalloc(plaintext_length);
        if(result==NULL)
        {
            hsecure_zero(plaintext,ciphertext_length);
            hfree(plaintext);
            return HPKCS7_ERROR_ALLOCATION;
        }
        memcpy(result,plaintext,plaintext_length);
        output->data=result;
        output->length=plaintext_length;
    }
    hsecure_zero(plaintext,ciphertext_length);
    hfree(plaintext);
    return HPKCS7_OK;
}

static bool hpkcs7_gcm_compute_tag(const haes_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t tag[16])
{
    if((ctx==NULL) || (iv==NULL) || (iv_length!=12U) || (tag==NULL))
    {
        return false;
    }
    if(((aad==NULL) && (aad_length!=0)) || ((ciphertext==NULL) && (ciphertext_length!=0)))
    {
        return false;
    }
    if((aad_length > (SIZE_MAX/8U)) || (ciphertext_length > (SIZE_MAX/8U)))
    {
        return false;
    }
    uint8_t y[16];
    memset(y,0,sizeof(y));
    haead_ghash_update(y,ctx->h,aad,aad_length);
    haead_ghash_update(y,ctx->h,ciphertext,ciphertext_length);
    uint8_t length_block[16];
    haead_ghash_length_block(length_block,(uint64_t)aad_length*8U,(uint64_t)ciphertext_length*8U);
    haead_ghash_update(y,ctx->h,length_block,sizeof(length_block));
    uint8_t j0[16];
    memset(j0,0,sizeof(j0));
    memcpy(j0,iv,12);
    j0[15]=1U;
    uint8_t encrypted_j0[16];
    haes_encrypt(j0,encrypted_j0,&ctx->key);
    for(size_t i=0; i<16U; i++)
    {
        tag[i]=(uint8_t)(encrypted_j0[i]^y[i]);
    }
    hsecure_zero(y,sizeof(y));
    hsecure_zero(length_block,sizeof(length_block));
    hsecure_zero(j0,sizeof(j0));
    hsecure_zero(encrypted_j0,sizeof(encrypted_j0));
    return true;
}

static hpkcs7_status_t hpkcs7_content_encrypt_with_key(const hpkcs7_content_cipher_params_t *cipher_params,const uint8_t *key,size_t key_length,const uint8_t *aad,size_t aad_length,const uint8_t *content,size_t content_length,hpkcs7_cipher_output_t *output,const hpkcs7_limits_t *limits)
{
    if((cipher_params==NULL) || (key==NULL) || (output==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((content==NULL) && (content_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((aad==NULL) && (aad_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(key_length!=cipher_params->key_length)
    {
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    if(content_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_cipher_t cipher=cipher_params->cipher;
    if(cipher==HPKCS7_CONTENT_CIPHER_DEFAULT)
    {
        cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
    }
    switch(cipher)
    {
    case HPKCS7_CONTENT_CIPHER_AES128_CBC:
    case HPKCS7_CONTENT_CIPHER_AES192_CBC:
    case HPKCS7_CONTENT_CIPHER_AES256_CBC:
        return hpkcs7_cbc_encrypt(key,key_length,cipher_params->iv,content,content_length,output,limits);
    case HPKCS7_CONTENT_CIPHER_AES128_GCM:
    case HPKCS7_CONTENT_CIPHER_AES192_GCM:
    case HPKCS7_CONTENT_CIPHER_AES256_GCM:
    {
        if((content_length>limits->max_content_length) || (content_length>limits->max_input_length))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        uint8_t *ciphertext=NULL;
        if(content_length>0)
        {
            ciphertext=(uint8_t *)hmalloc(content_length);
            if(ciphertext==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
        }
        haes_gcm_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        if(haes_gcm_set_key(&ctx,key,(int)(key_length*8U))!=0)
        {
            hsecure_zero(&ctx,sizeof(ctx));
            if(ciphertext!=NULL)
            {
                hsecure_zero(ciphertext,content_length);
                hfree(ciphertext);
            }
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        uint8_t full_tag[16];
        bool ok=haes_gcm_encrypt(&ctx,cipher_params->iv,cipher_params->iv_length,aad,aad_length,content,content_length,ciphertext,full_tag);
        hsecure_zero(&ctx,sizeof(ctx));
        if(!ok)
        {
            hsecure_zero(full_tag,sizeof(full_tag));
            if(ciphertext!=NULL)
            {
                hsecure_zero(ciphertext,content_length);
                hfree(ciphertext);
            }
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        memcpy(output->tag,full_tag,cipher_params->tag_length);
        output->tag_length=cipher_params->tag_length;
        hsecure_zero(full_tag,sizeof(full_tag));
        output->data=ciphertext;
        output->length=content_length;
    }
    break;
    case HPKCS7_CONTENT_CIPHER_AES128_CCM:
    case HPKCS7_CONTENT_CIPHER_AES192_CCM:
    case HPKCS7_CONTENT_CIPHER_AES256_CCM:
    {
        if((content_length>limits->max_content_length) || (content_length>limits->max_input_length))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        uint8_t *ciphertext=NULL;
        if(content_length>0)
        {
            ciphertext=(uint8_t *)hmalloc(content_length);
            if(ciphertext==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
        }
        hccm_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        if(hccm_set_key(&ctx,key,(int)(key_length*8U),cipher_params->tag_length)!=0)
        {
            hsecure_zero(&ctx,sizeof(ctx));
            if(ciphertext!=NULL)
            {
                hsecure_zero(ciphertext,content_length);
                hfree(ciphertext);
            }
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        uint8_t tag[16];
        memset(tag,0,sizeof(tag));
        bool ok=hccm_encrypt(&ctx,cipher_params->iv,cipher_params->iv_length,aad,aad_length,content,content_length,ciphertext,tag);
        hsecure_zero(&ctx,sizeof(ctx));
        if(!ok)
        {
            hsecure_zero(tag,sizeof(tag));
            if(ciphertext!=NULL)
            {
                hsecure_zero(ciphertext,content_length);
                hfree(ciphertext);
            }
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        memcpy(output->tag,tag,cipher_params->tag_length);
        output->tag_length=cipher_params->tag_length;
        hsecure_zero(tag,sizeof(tag));
        output->data=ciphertext;
        output->length=content_length;
    }
    break;
    case HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305:
    {
        if((content_length>limits->max_content_length) || (content_length>limits->max_input_length))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        uint8_t *ciphertext=NULL;
        if(content_length>0)
        {
            ciphertext=(uint8_t *)hmalloc(content_length);
            if(ciphertext==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
        }
        uint8_t tag[16];
        if(!hchacha20_poly1305_encrypt(key,cipher_params->iv,aad,aad_length,content,content_length,ciphertext,tag))
        {
            hsecure_zero(tag,sizeof(tag));
            if(ciphertext!=NULL)
            {
                hsecure_zero(ciphertext,content_length);
                hfree(ciphertext);
            }
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        memcpy(output->tag,tag,16);
        output->tag_length=16;
        hsecure_zero(tag,sizeof(tag));
        output->data=ciphertext;
        output->length=content_length;
    }
    break;
    default:
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_content_decrypt_with_key(const hpkcs7_content_cipher_params_t *cipher_params,const uint8_t *key,size_t key_length,const uint8_t *aad,size_t aad_length,const uint8_t *ciphertext,size_t ciphertext_length,const uint8_t *tag,size_t tag_length,hpkcs7_cipher_output_t *output,const hpkcs7_limits_t *limits)
{
    if((cipher_params==NULL) || (key==NULL) || (output==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((ciphertext==NULL) && (ciphertext_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((aad==NULL) && (aad_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(key_length!=cipher_params->key_length)
    {
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    if(ciphertext_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_cipher_t cipher=cipher_params->cipher;
    if(cipher==HPKCS7_CONTENT_CIPHER_DEFAULT)
    {
        cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
    }
    switch(cipher)
    {
    case HPKCS7_CONTENT_CIPHER_AES128_CBC:
    case HPKCS7_CONTENT_CIPHER_AES192_CBC:
    case HPKCS7_CONTENT_CIPHER_AES256_CBC:
        return hpkcs7_cbc_decrypt(key,key_length,cipher_params->iv,ciphertext,ciphertext_length,output,limits);
    case HPKCS7_CONTENT_CIPHER_AES128_GCM:
    case HPKCS7_CONTENT_CIPHER_AES192_GCM:
    case HPKCS7_CONTENT_CIPHER_AES256_GCM:
    {
        if((tag==NULL) || (tag_length!=cipher_params->tag_length) || (tag_length<12U) || (tag_length>16U))
        {
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        uint8_t *plaintext=NULL;
        if(ciphertext_length>0)
        {
            plaintext=(uint8_t *)hmalloc(ciphertext_length);
            if(plaintext==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
        }
        haes_gcm_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        if(haes_gcm_set_key(&ctx,key,(int)(key_length*8U))!=0)
        {
            hsecure_zero(&ctx,sizeof(ctx));
            if(plaintext!=NULL)
            {
                hsecure_zero(plaintext,ciphertext_length);
                hfree(plaintext);
            }
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        uint8_t computed[16];
        bool tag_ok=hpkcs7_gcm_compute_tag(&ctx,cipher_params->iv,cipher_params->iv_length,aad,aad_length,ciphertext,ciphertext_length,computed);
        if(tag_ok)
        {
            tag_ok=(hconstant_time_memcmp(computed,tag,tag_length)==0);
        }
        if(tag_ok && (ciphertext_length>0))
        {
            uint8_t counter[16];
            memset(counter,0,sizeof(counter));
            memcpy(counter,cipher_params->iv,cipher_params->iv_length);
            counter[15]=2U;
            haes_ctr_crypt(ciphertext,plaintext,ciphertext_length,&ctx.key,counter);
            hsecure_zero(counter,sizeof(counter));
        }
        hsecure_zero(computed,sizeof(computed));
        hsecure_zero(&ctx,sizeof(ctx));
        if(!tag_ok)
        {
            if(plaintext!=NULL)
            {
                hsecure_zero(plaintext,ciphertext_length);
                hfree(plaintext);
            }
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        output->data=plaintext;
        output->length=ciphertext_length;
    }
    break;
    case HPKCS7_CONTENT_CIPHER_AES128_CCM:
    case HPKCS7_CONTENT_CIPHER_AES192_CCM:
    case HPKCS7_CONTENT_CIPHER_AES256_CCM:
    {
        if((tag==NULL) || (tag_length!=cipher_params->tag_length))
        {
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        uint8_t *plaintext=NULL;
        if(ciphertext_length>0)
        {
            plaintext=(uint8_t *)hmalloc(ciphertext_length);
            if(plaintext==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
        }
        hccm_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        if(hccm_set_key(&ctx,key,(int)(key_length*8U),cipher_params->tag_length)!=0)
        {
            hsecure_zero(&ctx,sizeof(ctx));
            if(plaintext!=NULL)
            {
                hsecure_zero(plaintext,ciphertext_length);
                hfree(plaintext);
            }
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        bool ok=hccm_decrypt(&ctx,cipher_params->iv,cipher_params->iv_length,aad,aad_length,ciphertext,ciphertext_length,tag,plaintext);
        hsecure_zero(&ctx,sizeof(ctx));
        if(!ok)
        {
            if(plaintext!=NULL)
            {
                hsecure_zero(plaintext,ciphertext_length);
                hfree(plaintext);
            }
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        output->data=plaintext;
        output->length=ciphertext_length;
    }
    break;
    case HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305:
    {
        if((tag==NULL) || (tag_length!=16U))
        {
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        uint8_t *plaintext=NULL;
        if(ciphertext_length>0)
        {
            plaintext=(uint8_t *)hmalloc(ciphertext_length);
            if(plaintext==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
        }
        if(!hchacha20_poly1305_decrypt(key,cipher_params->iv,aad,aad_length,ciphertext,ciphertext_length,tag,plaintext))
        {
            if(plaintext!=NULL)
            {
                hsecure_zero(plaintext,ciphertext_length);
                hfree(plaintext);
            }
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        output->data=plaintext;
        output->length=ciphertext_length;
    }
    break;
    default:
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if((output->length>0) && (output->data==NULL))
    {
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    return HPKCS7_OK;
}

/* 密钥与曲线辅助 */

static const uint8_t hpkcs7_enc_oid_ec_public_key[] = {0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01};
static const uint8_t hpkcs7_enc_oid_x25519[] = {0x2B,0x65,0x6E};
static const uint8_t hpkcs7_enc_oid_x448[] = {0x2B,0x65,0x6F};
static const uint8_t hpkcs7_enc_oid_dh_public_number[] = {0x2A,0x86,0x48,0xCE,0x3E,0x02,0x01};
static const uint8_t hpkcs7_enc_oid_sm2_curve[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x82,0x2D};
static const uint8_t hpkcs7_enc_oid_gost256[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x01};
static const uint8_t hpkcs7_enc_oid_gost512[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x02};

static const uint8_t hpkcs7_enc_oid_p224[] = {0x2B,0x81,0x04,0x00,0x21};
static const uint8_t hpkcs7_enc_oid_p256[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
static const uint8_t hpkcs7_enc_oid_p384[] = {0x2B,0x81,0x04,0x00,0x22};
static const uint8_t hpkcs7_enc_oid_p521[] = {0x2B,0x81,0x04,0x00,0x23};
static const uint8_t hpkcs7_enc_oid_secp256k1[] = {0x2B,0x81,0x04,0x00,0x0A};
static const uint8_t hpkcs7_enc_oid_bp256[] = {0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x07};
static const uint8_t hpkcs7_enc_oid_bp384[] = {0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0B};
static const uint8_t hpkcs7_enc_oid_bp512[] = {0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0D};
static const uint8_t hpkcs7_enc_oid_bin163v1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x01};
static const uint8_t hpkcs7_enc_oid_bin163v2[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x02};
static const uint8_t hpkcs7_enc_oid_bin163v3[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x03};
static const uint8_t hpkcs7_enc_oid_bin176v1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x04};
static const uint8_t hpkcs7_enc_oid_bin191v1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x05};
static const uint8_t hpkcs7_enc_oid_bin191v2[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x06};
static const uint8_t hpkcs7_enc_oid_bin191v3[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x07};
static const uint8_t hpkcs7_enc_oid_bin208w1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0A};
static const uint8_t hpkcs7_enc_oid_bin239v1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0B};
static const uint8_t hpkcs7_enc_oid_bin239v2[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0C};
static const uint8_t hpkcs7_enc_oid_bin239v3[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0D};
static const uint8_t hpkcs7_enc_oid_bin272w1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x10};
static const uint8_t hpkcs7_enc_oid_bin304w1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x11};
static const uint8_t hpkcs7_enc_oid_bin359v1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x12};
static const uint8_t hpkcs7_enc_oid_bin368w1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x13};
static const uint8_t hpkcs7_enc_oid_bin431r1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x14};

typedef struct
{
    hx509_ec_curve_t curve;
    const uint8_t *oid;
    size_t oid_length;
} hpkcs7_ec_oid_entry_t;

static const hpkcs7_ec_oid_entry_t hpkcs7_ec_named_curves[]=
{
    {HX509_EC_CURVE_P224,hpkcs7_enc_oid_p224,sizeof(hpkcs7_enc_oid_p224)},
    {HX509_EC_CURVE_P256,hpkcs7_enc_oid_p256,sizeof(hpkcs7_enc_oid_p256)},
    {HX509_EC_CURVE_P384,hpkcs7_enc_oid_p384,sizeof(hpkcs7_enc_oid_p384)},
    {HX509_EC_CURVE_P521,hpkcs7_enc_oid_p521,sizeof(hpkcs7_enc_oid_p521)},
    {HX509_EC_CURVE_SECP256K1,hpkcs7_enc_oid_secp256k1,sizeof(hpkcs7_enc_oid_secp256k1)},
    {HX509_EC_CURVE_BRAINPOOL_P256R1,hpkcs7_enc_oid_bp256,sizeof(hpkcs7_enc_oid_bp256)},
    {HX509_EC_CURVE_BRAINPOOL_P384R1,hpkcs7_enc_oid_bp384,sizeof(hpkcs7_enc_oid_bp384)},
    {HX509_EC_CURVE_BRAINPOOL_P512R1,hpkcs7_enc_oid_bp512,sizeof(hpkcs7_enc_oid_bp512)},
    {HX509_EC_CURVE_C2PNB163V1,hpkcs7_enc_oid_bin163v1,sizeof(hpkcs7_enc_oid_bin163v1)},
    {HX509_EC_CURVE_C2PNB163V2,hpkcs7_enc_oid_bin163v2,sizeof(hpkcs7_enc_oid_bin163v2)},
    {HX509_EC_CURVE_C2PNB163V3,hpkcs7_enc_oid_bin163v3,sizeof(hpkcs7_enc_oid_bin163v3)},
    {HX509_EC_CURVE_C2PNB176V1,hpkcs7_enc_oid_bin176v1,sizeof(hpkcs7_enc_oid_bin176v1)},
    {HX509_EC_CURVE_C2TNB191V1,hpkcs7_enc_oid_bin191v1,sizeof(hpkcs7_enc_oid_bin191v1)},
    {HX509_EC_CURVE_C2TNB191V2,hpkcs7_enc_oid_bin191v2,sizeof(hpkcs7_enc_oid_bin191v2)},
    {HX509_EC_CURVE_C2TNB191V3,hpkcs7_enc_oid_bin191v3,sizeof(hpkcs7_enc_oid_bin191v3)},
    {HX509_EC_CURVE_C2PNB208W1,hpkcs7_enc_oid_bin208w1,sizeof(hpkcs7_enc_oid_bin208w1)},
    {HX509_EC_CURVE_C2TNB239V1,hpkcs7_enc_oid_bin239v1,sizeof(hpkcs7_enc_oid_bin239v1)},
    {HX509_EC_CURVE_C2TNB239V2,hpkcs7_enc_oid_bin239v2,sizeof(hpkcs7_enc_oid_bin239v2)},
    {HX509_EC_CURVE_C2TNB239V3,hpkcs7_enc_oid_bin239v3,sizeof(hpkcs7_enc_oid_bin239v3)},
    {HX509_EC_CURVE_C2PNB272W1,hpkcs7_enc_oid_bin272w1,sizeof(hpkcs7_enc_oid_bin272w1)},
    {HX509_EC_CURVE_C2PNB304W1,hpkcs7_enc_oid_bin304w1,sizeof(hpkcs7_enc_oid_bin304w1)},
    {HX509_EC_CURVE_C2TNB359V1,hpkcs7_enc_oid_bin359v1,sizeof(hpkcs7_enc_oid_bin359v1)},
    {HX509_EC_CURVE_C2PNB368W1,hpkcs7_enc_oid_bin368w1,sizeof(hpkcs7_enc_oid_bin368w1)},
    {HX509_EC_CURVE_C2TNB431R1,hpkcs7_enc_oid_bin431r1,sizeof(hpkcs7_enc_oid_bin431r1)}
};

static bool hpkcs7_ec_curve_from_oid(const uint8_t *oid,size_t oid_length,hx509_ec_curve_t *curve)
{
    if((oid==NULL) || (curve==NULL))
    {
        return false;
    }
    for(size_t i=0; i<sizeof(hpkcs7_ec_named_curves)/sizeof(hpkcs7_ec_named_curves[0]); i++)
    {
        if((hpkcs7_ec_named_curves[i].oid_length==oid_length)
                && (memcmp(hpkcs7_ec_named_curves[i].oid,oid,oid_length)==0))
        {
            *curve=hpkcs7_ec_named_curves[i].curve;
            return true;
        }
    }
    return false;
}

static const uint8_t *hpkcs7_ec_oid_from_curve(hx509_ec_curve_t curve,size_t *oid_length)
{
    for(size_t i=0; i<sizeof(hpkcs7_ec_named_curves)/sizeof(hpkcs7_ec_named_curves[0]); i++)
    {
        if(hpkcs7_ec_named_curves[i].curve==curve)
        {
            if(oid_length!=NULL)
            {
                *oid_length=hpkcs7_ec_named_curves[i].oid_length;
            }
            return hpkcs7_ec_named_curves[i].oid;
        }
    }
    if(oid_length!=NULL)
    {
        *oid_length=0;
    }
    return NULL;
}

static const hecdsa_bin_curve_t *hpkcs7_ec_bin_curve(hx509_ec_curve_t curve)
{
    switch(curve)
    {
    case HX509_EC_CURVE_C2PNB163V1: return &hecdsa_bin_curve_c2pnb163v1;
    case HX509_EC_CURVE_C2PNB163V2: return &hecdsa_bin_curve_c2pnb163v2;
    case HX509_EC_CURVE_C2PNB163V3: return &hecdsa_bin_curve_c2pnb163v3;
    case HX509_EC_CURVE_C2PNB176V1: return &hecdsa_bin_curve_c2pnb176v1;
    case HX509_EC_CURVE_C2TNB191V1: return &hecdsa_bin_curve_c2tnb191v1;
    case HX509_EC_CURVE_C2TNB191V2: return &hecdsa_bin_curve_c2tnb191v2;
    case HX509_EC_CURVE_C2TNB191V3: return &hecdsa_bin_curve_c2tnb191v3;
    case HX509_EC_CURVE_C2PNB208W1: return &hecdsa_bin_curve_c2pnb208w1;
    case HX509_EC_CURVE_C2TNB239V1: return &hecdsa_bin_curve_c2tnb239v1;
    case HX509_EC_CURVE_C2TNB239V2: return &hecdsa_bin_curve_c2tnb239v2;
    case HX509_EC_CURVE_C2TNB239V3: return &hecdsa_bin_curve_c2tnb239v3;
    case HX509_EC_CURVE_C2PNB272W1: return &hecdsa_bin_curve_c2pnb272w1;
    case HX509_EC_CURVE_C2PNB304W1: return &hecdsa_bin_curve_c2pnb304w1;
    case HX509_EC_CURVE_C2TNB359V1: return &hecdsa_bin_curve_c2tnb359v1;
    case HX509_EC_CURVE_C2PNB368W1: return &hecdsa_bin_curve_c2pnb368w1;
    case HX509_EC_CURVE_C2TNB431R1: return &hecdsa_bin_curve_c2tnb431r1;
    default: return NULL;
    }
}

static size_t hpkcs7_ec_curve_bytes(hx509_ec_curve_t curve)
{
    switch(curve)
    {
    case HX509_EC_CURVE_P224: return 28U;
    case HX509_EC_CURVE_P256:
    case HX509_EC_CURVE_SECP256K1:
    case HX509_EC_CURVE_BRAINPOOL_P256R1: return 32U;
    case HX509_EC_CURVE_P384:
    case HX509_EC_CURVE_BRAINPOOL_P384R1: return 48U;
    case HX509_EC_CURVE_BRAINPOOL_P512R1: return 64U;
    case HX509_EC_CURVE_P521: return 66U;
    default:
    {
        const hecdsa_bin_curve_t *bin=hpkcs7_ec_bin_curve(curve);
        return (bin!=NULL)?bin->bytes:0U;
    }
    }
}

static bool hpkcs7_ec_public_from_private(hx509_ec_curve_t curve,const uint8_t *priv,size_t priv_length,uint8_t *public_key,size_t *public_key_length)
{
    size_t bytes=hpkcs7_ec_curve_bytes(curve);
    if((bytes==0U) || (priv==NULL) || (priv_length==0U) || (priv_length>bytes)
            || (public_key==NULL) || (public_key_length==NULL) || (*public_key_length<bytes+1U))
    {
        return false;
    }
    uint8_t scalar[HECDSA_BIN_MAX_BYTES];
    memset(scalar,0,sizeof(scalar));
    memcpy(scalar+bytes-priv_length,priv,priv_length);
    bool ok=false;
    const hecdsa_bin_curve_t *bin=hpkcs7_ec_bin_curve(curve);
    if(bin!=NULL)
    {
        ok=hecdsa_bin_public_key_from_private(bin,public_key,scalar);
    }
    else
    {
        switch(curve)
        {
        case HX509_EC_CURVE_P224:
            ok=hecdsa224_public_key_from_private(&hecdsa224_curve_secp224r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_P256:
            ok=hecdsa256_public_key_from_private(&hecdsa256_curve_secp256r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_SECP256K1:
            ok=hecdsa256_public_key_from_private(&hecdsa256_curve_secp256k1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P256R1:
            ok=hecdsa256_public_key_from_private(&hecdsa256_curve_brainpoolP256r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_P384:
            ok=hecdsa384_public_key_from_private(&hecdsa384_curve_secp384r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P384R1:
            ok=hecdsa384_public_key_from_private(&hecdsa384_curve_brainpoolP384r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_P521:
            ok=hecdsa521_public_key_from_private(&hecdsa521_curve_secp521r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P512R1:
            ok=hecdsa512_public_key_from_private(&hecdsa512_curve_brainpoolP512r1,(uint8_t *)public_key,scalar)!=0;
            break;
        default:
            ok=false;
            break;
        }
    }
    hsecure_zero(scalar,sizeof(scalar));
    if(ok)
    {
        *public_key_length=bytes+1U;
    }
    return ok;
}

static bool hpkcs7_ec_keygen(hx509_ec_curve_t curve,uint8_t *public_key,size_t *public_key_length,uint8_t *private_key,size_t *private_key_length)
{
    size_t bytes=hpkcs7_ec_curve_bytes(curve);
    if((bytes==0U) || (public_key==NULL) || (public_key_length==NULL) || (private_key==NULL)
            || (private_key_length==NULL) || (*public_key_length<bytes+1U) || (*private_key_length<bytes))
    {
        return false;
    }
    uint8_t scalar[HECDSA_BIN_MAX_BYTES];
    memset(scalar,0,sizeof(scalar));
    bool ok=false;
    const hecdsa_bin_curve_t *bin=hpkcs7_ec_bin_curve(curve);
    if(bin!=NULL)
    {
        ok=hecdsa_bin_keygen(bin,public_key,scalar);
    }
    else
    {
        switch(curve)
        {
        case HX509_EC_CURVE_P224:
            ok=hecdsa224_keygen(&hecdsa224_curve_secp224r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_P256:
            ok=hecdsa256_keygen(&hecdsa256_curve_secp256r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_SECP256K1:
            ok=hecdsa256_keygen(&hecdsa256_curve_secp256k1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P256R1:
            ok=hecdsa256_keygen(&hecdsa256_curve_brainpoolP256r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_P384:
            ok=hecdsa384_keygen(&hecdsa384_curve_secp384r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P384R1:
            ok=hecdsa384_keygen(&hecdsa384_curve_brainpoolP384r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_P521:
            ok=hecdsa521_keygen(&hecdsa521_curve_secp521r1,(uint8_t *)public_key,scalar)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P512R1:
            ok=hecdsa512_keygen(&hecdsa512_curve_brainpoolP512r1,(uint8_t *)public_key,scalar)!=0;
            break;
        default:
            ok=false;
            break;
        }
    }
    if(ok)
    {
        memcpy(private_key,scalar,bytes);
        *private_key_length=bytes;
        *public_key_length=bytes+1U;
    }
    hsecure_zero(scalar,sizeof(scalar));
    return ok;
}

static bool hpkcs7_ec_public_decompress(hx509_ec_curve_t curve,const uint8_t *compressed,size_t compressed_length,uint8_t *xy,size_t *xy_length)
{
    size_t bytes=hpkcs7_ec_curve_bytes(curve);
    if((bytes==0U) || (compressed==NULL) || (compressed_length!=bytes+1U) || (xy==NULL) || (xy_length==NULL) || (*xy_length<2U*bytes))
    {
        return false;
    }
    const hecdsa_bin_curve_t *bin=hpkcs7_ec_bin_curve(curve);
    if(bin!=NULL)
    {
        if(hecdsa_bin_public_key_decompress(bin,xy,compressed))
        {
            *xy_length=2U*bytes;
            return true;
        }
        return false;
    }
    int result=0;
    switch(curve)
    {
    case HX509_EC_CURVE_P224: result=hecdsa224_public_key_decompress(&hecdsa224_curve_secp224r1,(const uint8_t *)compressed,xy); break;
    case HX509_EC_CURVE_P256: result=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256r1,(const uint8_t *)compressed,xy); break;
    case HX509_EC_CURVE_SECP256K1: result=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256k1,(const uint8_t *)compressed,xy); break;
    case HX509_EC_CURVE_BRAINPOOL_P256R1: result=hecdsa256_public_key_decompress(&hecdsa256_curve_brainpoolP256r1,(const uint8_t *)compressed,xy); break;
    case HX509_EC_CURVE_P384: result=hecdsa384_public_key_decompress(&hecdsa384_curve_secp384r1,(const uint8_t *)compressed,xy); break;
    case HX509_EC_CURVE_BRAINPOOL_P384R1: result=hecdsa384_public_key_decompress(&hecdsa384_curve_brainpoolP384r1,(const uint8_t *)compressed,xy); break;
    case HX509_EC_CURVE_P521: result=hecdsa521_public_key_decompress(&hecdsa521_curve_secp521r1,(const uint8_t *)compressed,xy); break;
    case HX509_EC_CURVE_BRAINPOOL_P512R1: result=hecdsa512_public_key_decompress(&hecdsa512_curve_brainpoolP512r1,(const uint8_t *)compressed,xy); break;
    default: result=0; break;
    }
    if(result)
    {
        *xy_length=2U*bytes;
        return true;
    }
    return false;
}

static bool hpkcs7_ec_normalize_peer(hx509_ec_curve_t curve,const uint8_t *raw,size_t raw_length,uint8_t *compressed,size_t *compressed_length)
{
    size_t bytes=hpkcs7_ec_curve_bytes(curve);
    if((bytes==0U) || (raw==NULL) || (compressed==NULL) || (compressed_length==NULL) || (*compressed_length<bytes+1U))
    {
        return false;
    }
    if((raw_length==bytes+1U) && ((raw[0]==0x02U) || (raw[0]==0x03U)))
    {
        uint8_t xy[HECDSA_BIN_MAX_BYTES*2U];
        size_t xy_length=sizeof(xy);
        if(!hpkcs7_ec_public_decompress(curve,raw,raw_length,xy,&xy_length))
        {
            return false;
        }
        memcpy(compressed,raw,raw_length);
        *compressed_length=raw_length;
        return true;
    }
    if((raw_length==1U+2U*bytes) && (raw[0]==0x04U))
    {
        uint8_t candidate[HECDSA_BIN_MAX_BYTES+1U];
        uint8_t xy[HECDSA_BIN_MAX_BYTES*2U];
        for(uint8_t prefix=0x02U; prefix<=0x03U; prefix++)
        {
            candidate[0]=prefix;
            memcpy(candidate+1U,raw+1U,bytes);
            size_t xy_length=sizeof(xy);
            if(hpkcs7_ec_public_decompress(curve,candidate,bytes+1U,xy,&xy_length)
                    && (xy_length==2U*bytes)
                    && (memcmp(xy,raw+1U,2U*bytes)==0))
            {
                memcpy(compressed,candidate,bytes+1U);
                *compressed_length=bytes+1U;
                return true;
            }
        }
    }
    return false;
}

static bool hpkcs7_ec_uncompressed_from_compressed(hx509_ec_curve_t curve,const uint8_t *compressed,size_t compressed_length,uint8_t *uncompressed,size_t *uncompressed_length)
{
    size_t bytes=hpkcs7_ec_curve_bytes(curve);
    if((bytes==0U) || (uncompressed==NULL) || (uncompressed_length==NULL) || (*uncompressed_length<1U+2U*bytes))
    {
        return false;
    }
    uint8_t xy[HECDSA_BIN_MAX_BYTES*2U];
    size_t xy_length=sizeof(xy);
    if(!hpkcs7_ec_public_decompress(curve,compressed,compressed_length,xy,&xy_length))
    {
        return false;
    }
    uncompressed[0]=0x04U;
    memcpy(uncompressed+1U,xy,2U*bytes);
    *uncompressed_length=1U+2U*bytes;
    return true;
}

static bool hpkcs7_ec_ecdh(hx509_ec_curve_t curve,const uint8_t *peer_compressed,size_t peer_length,const uint8_t *priv,size_t priv_length,uint8_t *shared,size_t *shared_length)
{
    size_t bytes=hpkcs7_ec_curve_bytes(curve);
    if((bytes==0U) || (peer_length!=bytes+1U) || (priv==NULL) || (priv_length==0U) || (priv_length>bytes)
            || (shared==NULL) || (shared_length==NULL) || (*shared_length<bytes))
    {
        return false;
    }
    uint8_t scalar[HECDSA_BIN_MAX_BYTES];
    memset(scalar,0,sizeof(scalar));
    memcpy(scalar+bytes-priv_length,priv,priv_length);
    bool ok=false;
    const hecdsa_bin_curve_t *bin=hpkcs7_ec_bin_curve(curve);
    if(bin!=NULL)
    {
        ok=hecdsa_bin_ecdh(bin,shared,peer_compressed,scalar);
    }
    else
    {
        switch(curve)
        {
        case HX509_EC_CURVE_P224:
            ok=hecdsa224_ecdh256_keygen(&hecdsa224_curve_secp224r1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        case HX509_EC_CURVE_P256:
            ok=hecdsa256_ecdh256_keygen(&hecdsa256_curve_secp256r1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        case HX509_EC_CURVE_SECP256K1:
            ok=hecdsa256_ecdh256_keygen(&hecdsa256_curve_secp256k1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P256R1:
            ok=hecdsa256_ecdh256_keygen(&hecdsa256_curve_brainpoolP256r1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        case HX509_EC_CURVE_P384:
            ok=hecdsa384_ecdh256_keygen(&hecdsa384_curve_secp384r1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P384R1:
            ok=hecdsa384_ecdh256_keygen(&hecdsa384_curve_brainpoolP384r1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        case HX509_EC_CURVE_P521:
            ok=hecdsa521_ecdh256_keygen(&hecdsa521_curve_secp521r1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        case HX509_EC_CURVE_BRAINPOOL_P512R1:
            ok=hecdsa512_ecdh256_keygen(&hecdsa512_curve_brainpoolP512r1,(const uint8_t *)peer_compressed,scalar,shared)!=0;
            break;
        default:
            ok=false;
            break;
        }
    }
    hsecure_zero(scalar,sizeof(scalar));
    if(ok)
    {
        *shared_length=bytes;
    }
    else
    {
        hsecure_zero(shared,bytes);
    }
    return ok;
}

static hpkcs7_status_t hpkcs7_rsa_raw_public(const hrsa_key_t *key,const uint8_t *input,size_t input_length,uint8_t *output,size_t *output_length)
{
    if((key==NULL) || (input==NULL) || (output==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || (input_length!=key_bytes) || (*output_length<key_bytes))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    size_t public_size=hrsa_public_key_size(bits);
    size_t context_size=hrsa_context_size(bits);
    if((public_size==0U) || (context_size==0U))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    uint8_t *public_buffer=(uint8_t *)hmalloc(public_size);
    uint8_t *context_buffer=(uint8_t *)hmalloc(context_size);
    if((public_buffer==NULL) || (context_buffer==NULL))
    {
        if(public_buffer!=NULL) hfree(public_buffer);
        if(context_buffer!=NULL) hfree(context_buffer);
        return HPKCS7_ERROR_ALLOCATION;
    }
    bool ok=false;
    hrsa_public_key_t *public_key=hrsa_public_key_init(public_buffer,public_size,bits);
    hrsa_context_t *context=hrsa_context_init(context_buffer,context_size,bits);
    if((public_key!=NULL) && (context!=NULL))
    {
        hrsa_public_key_load_n(public_key,key->n,key->n_length);
        hrsa_public_key_load_e(public_key,key->e,key->e_length);
        if(hrsa_public_key_is_ok(public_key))
        {
            ok=hrsa_decipher(context,output,input,public_key);
        }
    }
    if(!ok)
    {
        hsecure_zero(output,key_bytes);
    }
    else
    {
        *output_length=key_bytes;
    }
    hsecure_zero(public_buffer,public_size);
    hsecure_zero(context_buffer,context_size);
    hfree(public_buffer);
    hfree(context_buffer);
    return ok?HPKCS7_OK:HPKCS7_ERROR_KEY_OPERATION_FAILED;
}

static hpkcs7_status_t hpkcs7_rsa_raw_private(const hrsa_key_t *key,const uint8_t *input,size_t input_length,uint8_t *output,size_t *output_length)
{
    if((key==NULL) || (input==NULL) || (output==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || (input_length!=key_bytes) || (*output_length<key_bytes))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    size_t private_size=hrsa_private_key_size(bits);
    size_t context_size=hrsa_context_size(bits);
    if((private_size==0U) || (context_size==0U))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    uint8_t *private_buffer=(uint8_t *)hmalloc(private_size);
    uint8_t *context_buffer=(uint8_t *)hmalloc(context_size);
    if((private_buffer==NULL) || (context_buffer==NULL))
    {
        if(private_buffer!=NULL) hfree(private_buffer);
        if(context_buffer!=NULL) hfree(context_buffer);
        return HPKCS7_ERROR_ALLOCATION;
    }
    bool ok=false;
    hrsa_private_key_t *private_key=hrsa_private_key_init(private_buffer,private_size,bits);
    hrsa_context_t *context=hrsa_context_init(context_buffer,context_size,bits);
    if((private_key!=NULL) && (context!=NULL))
    {
        hrsa_private_key_load_n(private_key,key->n,key->n_length);
        hrsa_private_key_load_d(private_key,key->d,key->d_length);
        if(hrsa_private_key_is_ok(private_key))
        {
            ok=hrsa_encipher(context,output,input,private_key);
        }
    }
    if(!ok)
    {
        hsecure_zero(output,key_bytes);
    }
    else
    {
        *output_length=key_bytes;
    }
    hsecure_zero(private_buffer,private_size);
    hsecure_zero(context_buffer,context_size);
    hfree(private_buffer);
    hfree(context_buffer);
    return ok?HPKCS7_OK:HPKCS7_ERROR_KEY_OPERATION_FAILED;
}

static bool hpkcs7_rsa_key_from_x509_private(const hx509_private_key_t *key,hrsa_key_t *rsa)
{
    if((key==NULL) || (rsa==NULL))
    {
        return false;
    }
    memset(rsa,0,sizeof(*rsa));
    if((key->rsa_n==NULL) || (key->rsa_n_length==0U) || (key->rsa_n_length>sizeof(rsa->n))
            || (key->rsa_d==NULL) || (key->rsa_d_length==0U) || (key->rsa_d_length>sizeof(rsa->d)))
    {
        return false;
    }
    memcpy(rsa->n,key->rsa_n,key->rsa_n_length);
    rsa->n_length=key->rsa_n_length;
    if((key->rsa_e!=NULL) && (key->rsa_e_length>0U) && (key->rsa_e_length<=sizeof(rsa->e)))
    {
        memcpy(rsa->e,key->rsa_e,key->rsa_e_length);
        rsa->e_length=key->rsa_e_length;
    }
    memcpy(rsa->d,key->rsa_d,key->rsa_d_length);
    rsa->d_length=key->rsa_d_length;
    return hrsa_key_private_is_ok(rsa);
}

static hpkcs7_status_t hpkcs7_rsa_pkcs1_encrypt(const hrsa_key_t *key,const uint8_t *plaintext,size_t plaintext_length,uint8_t **ciphertext,size_t *ciphertext_length,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (plaintext==NULL) || (plaintext_length==0U) || (ciphertext==NULL) || (ciphertext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || !hrsa_key_public_is_ok(key))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if((plaintext_length>hpkcs1_data_block_max_data_length(key_bytes)) || (key_bytes>limits->max_encrypted_key_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *block=(uint8_t *)hmalloc(key_bytes);
    uint8_t *result=(uint8_t *)hmalloc(key_bytes);
    if((block==NULL) || (result==NULL))
    {
        if(block!=NULL) hfree(block);
        if(result!=NULL) hfree(result);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(result,0,key_bytes);
    hpkcs7_status_t status=HPKCS7_OK;
    if(!hpkcs1_padding(block,key_bytes,plaintext,plaintext_length,HPKCS1_BT_TYPE_2))
    {
        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    if(status==HPKCS7_OK)
    {
        size_t output_length=key_bytes;
        status=hpkcs7_rsa_raw_public(key,block,key_bytes,result,&output_length);
    }
    hsecure_zero(block,key_bytes);
    hfree(block);
    if(status!=HPKCS7_OK)
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        return status;
    }
    *ciphertext=result;
    *ciphertext_length=key_bytes;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_rsa_pkcs1_decrypt(const hrsa_key_t *key,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t **plaintext,size_t *plaintext_length,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (ciphertext==NULL) || (plaintext==NULL) || (plaintext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *plaintext=NULL;
    *plaintext_length=0;
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || !hrsa_key_private_is_ok(key) || (ciphertext_length!=key_bytes) || (key_bytes>limits->max_encrypted_key_length))
    {
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t *block=(uint8_t *)hmalloc(key_bytes);
    if(block==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(block,0,key_bytes);
    size_t output_length=key_bytes;
    hpkcs7_status_t status=hpkcs7_rsa_raw_private(key,ciphertext,ciphertext_length,block,&output_length);
    const uint8_t *value=NULL;
    size_t value_length=0;
    if((status==HPKCS7_OK) && !hpkcs1_check_padding_ex(block,key_bytes,&value,&value_length,HPKCS1_BT_TYPE_2,true))
    {
        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    if((status==HPKCS7_OK) && ((value==NULL) || (value_length==0U)))
    {
        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    if(status==HPKCS7_OK)
    {
        uint8_t *result=(uint8_t *)hmalloc(value_length);
        if(result==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            memcpy(result,value,value_length);
            *plaintext=result;
            *plaintext_length=value_length;
        }
    }
    hsecure_zero(block,key_bytes);
    hfree(block);
    return status;
}

static hpkcs7_status_t hpkcs7_rsa_oaep_encrypt(const hrsa_key_t *key,hx509_digest_algorithm_t digest,hx509_digest_algorithm_t mgf_digest,const uint8_t *label,size_t label_length,const uint8_t *plaintext,size_t plaintext_length,uint8_t **ciphertext,size_t *ciphertext_length,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (plaintext==NULL) || (plaintext_length==0U) || (ciphertext==NULL) || (ciphertext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hrsa_oaep_hash_t hash=HRSA_OAEP_HASH_SHA1;
    hrsa_oaep_hash_t mgf_hash=HRSA_OAEP_HASH_SHA1;
    if(!hpkcs7_oaep_hash_from_digest(digest,&hash) || !hpkcs7_oaep_hash_from_digest(mgf_digest,&mgf_hash))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || !hrsa_key_public_is_ok(key) || (key_bytes>limits->max_encrypted_key_length))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    uint8_t *result=(uint8_t *)hmalloc(key_bytes);
    if(result==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(result,0,key_bytes);
    hrsa_oaep_context_t *context=(hrsa_oaep_context_t *)hmalloc(sizeof(hrsa_oaep_context_t));
    if(context==NULL)
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(context,0,sizeof(*context));
    size_t output_length=key_bytes;
    bool ok=hrsa_oaep_encrypt_ex(context,hash,mgf_hash,label,label_length,plaintext,plaintext_length,key,result,&output_length);
    hsecure_zero(context,sizeof(*context));
    hfree(context);
    if(!ok)
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    *ciphertext=result;
    *ciphertext_length=output_length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_rsa_oaep_decrypt(const hrsa_key_t *key,hx509_digest_algorithm_t digest,hx509_digest_algorithm_t mgf_digest,const uint8_t *label,size_t label_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t **plaintext,size_t *plaintext_length,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (ciphertext==NULL) || (plaintext==NULL) || (plaintext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *plaintext=NULL;
    *plaintext_length=0;
    hrsa_oaep_hash_t hash=HRSA_OAEP_HASH_SHA1;
    hrsa_oaep_hash_t mgf_hash=HRSA_OAEP_HASH_SHA1;
    if(!hpkcs7_oaep_hash_from_digest(digest,&hash) || !hpkcs7_oaep_hash_from_digest(mgf_digest,&mgf_hash))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || !hrsa_key_private_is_ok(key) || (ciphertext_length!=key_bytes) || (key_bytes>limits->max_encrypted_key_length))
    {
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t *result=(uint8_t *)hmalloc(key_bytes);
    if(result==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(result,0,key_bytes);
    hrsa_oaep_context_t *context=(hrsa_oaep_context_t *)hmalloc(sizeof(hrsa_oaep_context_t));
    if(context==NULL)
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(context,0,sizeof(*context));
    size_t output_length=key_bytes;
    bool ok=hrsa_oaep_decrypt_ex(context,hash,mgf_hash,label,label_length,ciphertext,ciphertext_length,key,result,&output_length);
    hsecure_zero(context,sizeof(*context));
    hfree(context);
    if((!ok) || (output_length==0U))
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t *trimmed=(uint8_t *)hmalloc(output_length);
    if(trimmed==NULL)
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memcpy(trimmed,result,output_length);
    hsecure_zero(result,key_bytes);
    hfree(result);
    *plaintext=trimmed;
    *plaintext_length=output_length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_rsa_kem_encapsulate(const hrsa_key_t *key,uint8_t **ciphertext,size_t *ciphertext_length,uint8_t *shared,size_t *shared_length,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (ciphertext==NULL) || (ciphertext_length==NULL) || (shared==NULL) || (shared_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *ciphertext=NULL;
    *ciphertext_length=0;
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || !hrsa_key_public_is_ok(key) || (key_bytes>limits->max_encrypted_key_length) || (*shared_length<key_bytes))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    uint8_t *result=(uint8_t *)hmalloc(key_bytes);
    if(result==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(result,0,key_bytes);
    hrsa_kem_context_t *context=(hrsa_kem_context_t *)hmalloc(sizeof(hrsa_kem_context_t));
    if(context==NULL)
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(context,0,sizeof(*context));
    size_t output_length=key_bytes;
    size_t secret_length=*shared_length;
    bool ok=hrsa_kem_encapsulate(context,key,result,&output_length,shared,&secret_length);
    hsecure_zero(context,sizeof(*context));
    hfree(context);
    if(!ok)
    {
        hsecure_zero(result,key_bytes);
        hfree(result);
        hsecure_zero(shared,key_bytes);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    *ciphertext=result;
    *ciphertext_length=output_length;
    *shared_length=secret_length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_rsa_kem_decapsulate(const hrsa_key_t *key,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *shared,size_t *shared_length,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (ciphertext==NULL) || (shared==NULL) || (shared_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    size_t bits=hrsa_key_bits(key);
    size_t key_bytes=hrsa_key_bytes(bits);
    if((bits==0U) || (key_bytes==0U) || !hrsa_key_private_is_ok(key) || (ciphertext_length!=key_bytes) || (key_bytes>limits->max_encrypted_key_length) || (*shared_length<key_bytes))
    {
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    hrsa_kem_context_t *context=(hrsa_kem_context_t *)hmalloc(sizeof(hrsa_kem_context_t));
    if(context==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(context,0,sizeof(*context));
    size_t secret_length=*shared_length;
    bool ok=hrsa_kem_decapsulate(context,key,ciphertext,ciphertext_length,shared,&secret_length);
    hsecure_zero(context,sizeof(*context));
    hfree(context);
    if(!ok)
    {
        hsecure_zero(shared,key_bytes);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    *shared_length=secret_length;
    return HPKCS7_OK;
}

/* SubjectPublicKeyInfo解析与构造 */

typedef enum
{
    HPKCS7_SPKI_NONE = 0,
    HPKCS7_SPKI_RSA,
    HPKCS7_SPKI_EC,
    HPKCS7_SPKI_X25519,
    HPKCS7_SPKI_X448,
    HPKCS7_SPKI_SM2,
    HPKCS7_SPKI_DH,
    HPKCS7_SPKI_GOST,
    HPKCS7_SPKI_ML_KEM_512,
    HPKCS7_SPKI_ML_KEM_768,
    HPKCS7_SPKI_ML_KEM_1024
} hpkcs7_spki_type_t;

typedef struct
{
    hpkcs7_spki_type_t type;
    hrsa_key_t rsa;
    hx509_ec_curve_t ec_curve;
    hgost_curve_id_t gost_curve;
    uint8_t key_bytes[HPKCS7_SPKI_KEY_BYTES];
    size_t key_length;
} hpkcs7_spki_info_t;

static bool hpkcs7_alg_oid_equals(const hpkcs7_algorithm_identifier_t *algorithm,const uint8_t *oid,size_t oid_length)
{
    return (algorithm!=NULL) && (oid!=NULL) && (algorithm->algorithm.length==oid_length)
           && (memcmp(algorithm->algorithm.data,oid,oid_length)==0);
}

static bool hpkcs7_alg_parameters_absent(const hpkcs7_algorithm_identifier_t *algorithm)
{
    return (algorithm!=NULL) && !algorithm->has_parameters && (algorithm->parameters==NULL) && (algorithm->parameters_length==0);
}

static bool hpkcs7_alg_parameters_oid_content(const hpkcs7_algorithm_identifier_t *algorithm,const uint8_t **oid,size_t *oid_length)
{
    if((algorithm==NULL) || (oid==NULL) || (oid_length==NULL) || !algorithm->has_parameters
            || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
    {
        return false;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,NULL);
    hpkcs7_tlv_t tlv;
    size_t consumed=0;
    if((hpkcs7_read_der_shallow(&state,algorithm->parameters,algorithm->parameters_length,0,&tlv,&consumed)!=HPKCS7_OK)
            || (consumed!=algorithm->parameters_length)
            || !hpkcs7_tlv_is_universal(&tlv,HASN1_BER_TYPE_TAG_IDENTIFIER,false))
    {
        return false;
    }
    *oid=tlv.value;
    *oid_length=tlv.value_length;
    return true;
}

static bool hpkcs7_integer_magnitude(const hpkcs7_tlv_t *tlv,const uint8_t **magnitude,size_t *magnitude_length)
{
    if((tlv==NULL) || (magnitude==NULL) || (magnitude_length==NULL)
            || !hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_INTEGER,false)
            || (tlv->value_length==0) || ((tlv->value[0]&0x80U)!=0))
    {
        return false;
    }
    size_t offset=0;
    while((offset+1U<tlv->value_length) && (tlv->value[offset]==0U))
    {
        offset++;
    }
    if((offset==tlv->value_length) || ((offset+1U==tlv->value_length) && (tlv->value[offset]==0U)))
    {
        return false;
    }
    *magnitude=tlv->value+offset;
    *magnitude_length=tlv->value_length-offset;
    return true;
}

static hpkcs7_status_t hpkcs7_parse_spki(const uint8_t *spki,size_t spki_length,const hpkcs7_limits_t *limits,hpkcs7_spki_info_t *info)
{
    if((spki==NULL) || (spki_length==0U) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    memset(info,0,sizeof(*info));
    if(spki_length>effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,spki,spki_length,0,&root,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=spki_length))
    {
        return (status==HPKCS7_OK)?HPKCS7_ERROR_TRAILING_DATA:status;
    }
    if(!hpkcs7_tlv_is_universal(&root,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
    hpkcs7_tlv_t algorithm_tlv;
    status=hpkcs7_cursor_next(&cursor,&algorithm_tlv);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&algorithm_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_tlv_t key_tlv;
    status=hpkcs7_cursor_next(&cursor,&key_tlv);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&key_tlv,HASN1_BER_TYPE_TAG_BITSTRING,false)
            || (key_tlv.value_length<1U) || (key_tlv.value[0]!=0U) || hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_algorithm_identifier_t algorithm;
    hpkcs7_algorithm_identifier_init(&algorithm);
    status=hpkcs7_algorithm_identifier_parse(algorithm_tlv.raw,algorithm_tlv.length,&algorithm,&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_algorithm_identifier_free(&algorithm);
        return status;
    }
    const uint8_t *key_data=key_tlv.value+1U;
    size_t key_length=key_tlv.value_length-1U;
    bool parsed=false;
    bool is_rsa_oid=hpkcs7_alg_oid_equals(&algorithm,hpkcs7_env_oid_rsa_encryption,sizeof(hpkcs7_env_oid_rsa_encryption));
    bool is_rsa_kem_oid=hpkcs7_alg_oid_equals(&algorithm,hpkcs7_env_oid_rsa_kem,sizeof(hpkcs7_env_oid_rsa_kem));
    if(is_rsa_oid || is_rsa_kem_oid)
    {
        if(is_rsa_kem_oid)
        {
            if(!hpkcs7_alg_parameters_absent(&algorithm))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        else if((!hpkcs7_alg_parameters_absent(&algorithm))
                && !((algorithm.has_parameters) && (algorithm.parameters_length==2U)
                        && (algorithm.parameters[0]==0x05U) && (algorithm.parameters[1]==0x00U)))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_tlv_t rsa_tlv;
            size_t rsa_consumed=0;
            status=hpkcs7_validate_der_prefix(&state,key_data,key_length,0,&rsa_tlv,&rsa_consumed);
            if((status!=HPKCS7_OK) || (rsa_consumed!=key_length)
                    || !hpkcs7_tlv_is_universal(&rsa_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                hpkcs7_cursor_t rsa_cursor;
                hpkcs7_cursor_init(&rsa_cursor,&state,rsa_tlv.value,rsa_tlv.value_length,1);
                hpkcs7_tlv_t n_tlv;
                hpkcs7_tlv_t e_tlv;
                status=hpkcs7_read_integer_tlv(&rsa_cursor,&n_tlv);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_read_integer_tlv(&rsa_cursor,&e_tlv);
                }
                if((status==HPKCS7_OK) && hpkcs7_cursor_has_more(&rsa_cursor))
                {
                    status=HPKCS7_ERROR_TRAILING_DATA;
                }
                const uint8_t *n=NULL;
                const uint8_t *e=NULL;
                size_t n_length=0;
                size_t e_length=0;
                if((status==HPKCS7_OK) && (!hpkcs7_integer_magnitude(&n_tlv,&n,&n_length)
                        || !hpkcs7_integer_magnitude(&e_tlv,&e,&e_length)
                        || (n_length>sizeof(info->rsa.n)) || (e_length>sizeof(info->rsa.e))))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                if(status==HPKCS7_OK)
                {
                    memcpy(info->rsa.n,n,n_length);
                    info->rsa.n_length=n_length;
                    memcpy(info->rsa.e,e,e_length);
                    info->rsa.e_length=e_length;
                    if(!hrsa_key_public_is_ok(&info->rsa))
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                }
            }
        }
        if(status==HPKCS7_OK)
        {
            info->type=HPKCS7_SPKI_RSA;
            parsed=true;
        }
    }
    else if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_ec_public_key,sizeof(hpkcs7_enc_oid_ec_public_key))
            || hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_sm2_curve,sizeof(hpkcs7_enc_oid_sm2_curve)))
    {
        const uint8_t *curve_oid=NULL;
        size_t curve_oid_length=0;
        bool is_sm2=hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_sm2_curve,sizeof(hpkcs7_enc_oid_sm2_curve));
        bool has_curve_oid=false;
        if(is_sm2)
        {
            if(algorithm.has_parameters)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        else if(hpkcs7_alg_parameters_absent(&algorithm))
        {
            /* Originator公钥可省略曲线参数，由接收者密钥确定曲线 */
        }
        else
        {
            if(!hpkcs7_alg_parameters_oid_content(&algorithm,&curve_oid,&curve_oid_length))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            else
            {
                has_curve_oid=true;
                if((curve_oid_length==sizeof(hpkcs7_enc_oid_sm2_curve))
                        && (memcmp(curve_oid,hpkcs7_enc_oid_sm2_curve,curve_oid_length)==0))
                {
                    is_sm2=true;
                }
            }
        }
        if(status==HPKCS7_OK)
        {
            if(is_sm2)
            {
                if((key_length!=HSM2_PUBLIC_KEY_SIZE) || (key_data[0]!=0x04U))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                if(status==HPKCS7_OK)
                {
                    memcpy(info->key_bytes,key_data,key_length);
                    info->key_length=key_length;
                    info->type=HPKCS7_SPKI_SM2;
                    parsed=true;
                }
            }
            else
            {
                hx509_ec_curve_t curve=HX509_EC_CURVE_UNKNOWN;
                if(has_curve_oid && !hpkcs7_ec_curve_from_oid(curve_oid,curve_oid_length,&curve))
                {
                    status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                }
                if((status==HPKCS7_OK) && (key_length==0U || key_length>sizeof(info->key_bytes)))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                if(status==HPKCS7_OK)
                {
                    memcpy(info->key_bytes,key_data,key_length);
                    info->key_length=key_length;
                    info->ec_curve=curve;
                    info->type=HPKCS7_SPKI_EC;
                    parsed=true;
                }
            }
        }
    }
    else if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_x25519,sizeof(hpkcs7_enc_oid_x25519)))
    {
        if(!hpkcs7_alg_parameters_absent(&algorithm) || (key_length!=HX25519_BYTES) || hpkcs7_is_zero_bytes(key_data,key_length))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            memcpy(info->key_bytes,key_data,key_length);
            info->key_length=key_length;
            info->type=HPKCS7_SPKI_X25519;
            parsed=true;
        }
    }
    else if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_x448,sizeof(hpkcs7_enc_oid_x448)))
    {
        if(!hpkcs7_alg_parameters_absent(&algorithm) || (key_length!=HX448_BYTES) || hpkcs7_is_zero_bytes(key_data,key_length))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            memcpy(info->key_bytes,key_data,key_length);
            info->key_length=key_length;
            info->type=HPKCS7_SPKI_X448;
            parsed=true;
        }
    }
    else if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_dh_public_number,sizeof(hpkcs7_enc_oid_dh_public_number)))
    {
        if((!hpkcs7_alg_parameters_absent(&algorithm))
                && !((algorithm.has_parameters) && (algorithm.parameters_length==2U)
                        && (algorithm.parameters[0]==0x05U) && (algorithm.parameters[1]==0x00U)))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_tlv_t y_tlv;
            size_t y_consumed=0;
            status=hpkcs7_validate_der_prefix(&state,key_data,key_length,0,&y_tlv,&y_consumed);
            if((status!=HPKCS7_OK) || (y_consumed!=key_length))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            const uint8_t *magnitude=NULL;
            size_t magnitude_length=0;
            if((status==HPKCS7_OK) && (!hpkcs7_integer_magnitude(&y_tlv,&magnitude,&magnitude_length)
                    || (magnitude_length>sizeof(info->key_bytes))))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                memcpy(info->key_bytes,magnitude,magnitude_length);
                info->key_length=magnitude_length;
                info->type=HPKCS7_SPKI_DH;
                parsed=true;
            }
        }
    }
    else if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_gost256,sizeof(hpkcs7_enc_oid_gost256))
            || hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_gost512,sizeof(hpkcs7_enc_oid_gost512)))
    {
        bool is512=hpkcs7_alg_oid_equals(&algorithm,hpkcs7_enc_oid_gost512,sizeof(hpkcs7_enc_oid_gost512));
        const uint8_t *curve_oid=NULL;
        size_t curve_oid_length=0;
        if(!hpkcs7_alg_parameters_oid_content(&algorithm,&curve_oid,&curve_oid_length))
        {
            if(algorithm.has_parameters && (algorithm.parameters!=NULL) && (algorithm.parameters_length>0))
            {
                hpkcs7_tlv_t params_tlv;
                size_t params_consumed=0;
                if((hpkcs7_validate_der_prefix(&state,algorithm.parameters,algorithm.parameters_length,0,&params_tlv,&params_consumed)==HPKCS7_OK)
                        && (params_consumed==algorithm.parameters_length)
                        && hpkcs7_tlv_is_universal(&params_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
                {
                    hpkcs7_cursor_t pcursor;
                    hpkcs7_cursor_init(&pcursor,&state,params_tlv.value,params_tlv.value_length,1);
                    hpkcs7_tlv_t curve_tlv;
                    if((hpkcs7_cursor_next(&pcursor,&curve_tlv)==HPKCS7_OK)
                            && hpkcs7_tlv_is_universal(&curve_tlv,HASN1_BER_TYPE_TAG_IDENTIFIER,false))
                    {
                        curve_oid=curve_tlv.value;
                        curve_oid_length=curve_tlv.value_length;
                    }
                }
            }
        }
        hgost_curve_id_t curve_id=HGOST_CURVE_UNKNOWN;
        const hgost_curve_t *gost_curve=NULL;
        if((curve_oid==NULL) || !hgost_curve_id_from_oid(curve_oid,curve_oid_length,&curve_id)
                || ((gost_curve=hgost_curve_get(curve_id))==NULL)
                || (gost_curve->bytes!=(is512?64U:32U)))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            const uint8_t *public_key=key_data;
            size_t public_key_length=key_length;
            if((key_length>=2U) && (key_data[0]==0x04U) && (key_data[1]==(uint8_t)(2U*gost_curve->bytes))
                    && (key_length==2U+2U*gost_curve->bytes))
            {
                public_key=key_data+2U;
                public_key_length=2U*gost_curve->bytes;
            }
            if((public_key_length!=2U*gost_curve->bytes) || !hgost_public_key_check(gost_curve,public_key))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                memcpy(info->key_bytes,public_key,public_key_length);
                info->key_length=public_key_length;
                info->gost_curve=curve_id;
                info->type=HPKCS7_SPKI_GOST;
                parsed=true;
            }
        }
    }
    else if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_env_oid_ml_kem_512,sizeof(hpkcs7_env_oid_ml_kem_512))
            || hpkcs7_alg_oid_equals(&algorithm,hpkcs7_env_oid_ml_kem_768,sizeof(hpkcs7_env_oid_ml_kem_768))
            || hpkcs7_alg_oid_equals(&algorithm,hpkcs7_env_oid_ml_kem_1024,sizeof(hpkcs7_env_oid_ml_kem_1024)))
    {
        hpkcs7_spki_type_t kem_type=HPKCS7_SPKI_ML_KEM_512;
        size_t expected_length=HMLKEM512_PUBLIC_KEY_BYTES;
        bool public_ok=false;
        if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_env_oid_ml_kem_768,sizeof(hpkcs7_env_oid_ml_kem_768)))
        {
            kem_type=HPKCS7_SPKI_ML_KEM_768;
            expected_length=HMLKEM768_PUBLIC_KEY_BYTES;
        }
        else if(hpkcs7_alg_oid_equals(&algorithm,hpkcs7_env_oid_ml_kem_1024,sizeof(hpkcs7_env_oid_ml_kem_1024)))
        {
            kem_type=HPKCS7_SPKI_ML_KEM_1024;
            expected_length=HMLKEM1024_PUBLIC_KEY_BYTES;
        }
        if((!hpkcs7_alg_parameters_absent(&algorithm))
                && !((algorithm.has_parameters) && (algorithm.parameters_length==2U)
                        && (algorithm.parameters[0]==0x05U) && (algorithm.parameters[1]==0x00U)))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        else if((key_length!=expected_length) || (key_length>sizeof(info->key_bytes)))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        else
        {
            if(kem_type==HPKCS7_SPKI_ML_KEM_512) public_ok=hmlkem512_check_encapsulation_key(key_data);
            else if(kem_type==HPKCS7_SPKI_ML_KEM_768) public_ok=hmlkem768_check_encapsulation_key(key_data);
            else public_ok=hmlkem1024_check_encapsulation_key(key_data);
            if(!public_ok)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            else
            {
                memcpy(info->key_bytes,key_data,key_length);
                info->key_length=key_length;
                info->type=kem_type;
                parsed=true;
            }
        }
    }
    else
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    hpkcs7_algorithm_identifier_free(&algorithm);
    if((status!=HPKCS7_OK) || !parsed)
    {
        hsecure_zero(info,sizeof(*info));
        return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_spki_build(const uint8_t *oid,size_t oid_length,const uint8_t *parameters,size_t parameters_length,const uint8_t *bits,size_t bits_length,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    if((oid==NULL) || (oid_length==0U) || (output==NULL) || (bits==NULL) || (bits_length==0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_algorithm_identifier_t algorithm;
    hpkcs7_algorithm_identifier_init(&algorithm);
    hpkcs7_status_t status=hpkcs7_algorithm_identifier_set(&algorithm,oid,oid_length,parameters,parameters_length,limits);
    if(status==HPKCS7_OK)
    {
        size_t alg_length=0;
        status=hpkcs7_algorithm_identifier_encode(&algorithm,NULL,0,&alg_length,limits);
        if(status==HPKCS7_OK)
        {
            uint8_t *alg_der=(uint8_t *)hmalloc(alg_length);
            if(alg_der==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            else
            {
                size_t encoded_length=alg_length;
                status=hpkcs7_algorithm_identifier_encode(&algorithm,alg_der,alg_length,&encoded_length,limits);
                if(status==HPKCS7_OK)
                {
                    hpkcs7_buffer_t bit_content;
                    hpkcs7_buffer_init(&bit_content);
                    static const uint8_t unused=0;
                    status=hpkcs7_buffer_append(&bit_content,&unused,1U);
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_buffer_append(&bit_content,bits,bits_length);
                    }
                    if(status==HPKCS7_OK)
                    {
                        hpkcs7_buffer_t sequence;
                        hpkcs7_buffer_init(&sequence);
                        status=hpkcs7_buffer_append(&sequence,alg_der,encoded_length);
                        if(status==HPKCS7_OK)
                        {
                            status=hpkcs7_buffer_append_tlv(&sequence,0x03,bit_content.data,bit_content.length);
                        }
                        if(status==HPKCS7_OK)
                        {
                            status=hpkcs7_buffer_append_tlv(output,0x30,sequence.data,sequence.length);
                        }
                        hpkcs7_buffer_free(&sequence);
                    }
                    hpkcs7_buffer_free(&bit_content);
                }
                hsecure_zero(alg_der,alg_length);
                hfree(alg_der);
            }
        }
    }
    hpkcs7_algorithm_identifier_free(&algorithm);
    return status;
}

static hpkcs7_status_t hpkcs7_spki_build_ec(const uint8_t *public_point,size_t public_point_length,hx509_ec_curve_t curve,bool is_sm2,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    const uint8_t *curve_oid=NULL;
    size_t curve_oid_length=0;
    if(is_sm2)
    {
        curve_oid=hpkcs7_enc_oid_sm2_curve;
        curve_oid_length=sizeof(hpkcs7_enc_oid_sm2_curve);
    }
    else
    {
        curve_oid=hpkcs7_ec_oid_from_curve(curve,&curve_oid_length);
    }
    if((curve_oid==NULL) || (curve_oid_length==0U))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    hpkcs7_buffer_t params;
    hpkcs7_buffer_init(&params);
    hpkcs7_status_t status=hpkcs7_buffer_append_oid(&params,curve_oid,curve_oid_length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_spki_build(hpkcs7_enc_oid_ec_public_key,sizeof(hpkcs7_enc_oid_ec_public_key),params.data,params.length,public_point,public_point_length,output,limits);
    }
    hpkcs7_buffer_free(&params);
    return status;
}

static hpkcs7_status_t hpkcs7_spki_build_simple(const uint8_t *oid,size_t oid_length,const uint8_t *bits,size_t bits_length,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    return hpkcs7_spki_build(oid,oid_length,NULL,0U,bits,bits_length,output,limits);
}

static hpkcs7_status_t hpkcs7_spki_build_dh(const uint8_t *public_y,size_t public_y_length,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    hpkcs7_buffer_t integer;
    hpkcs7_buffer_init(&integer);
    hpkcs7_status_t status=HPKCS7_OK;
    size_t offset=0;
    while((offset+1U<public_y_length) && (public_y[offset]==0U))
    {
        offset++;
    }
    if((offset>=public_y_length))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        uint8_t zero=0;
        bool prepend=(public_y[offset]&0x80U)!=0;
        hpkcs7_buffer_t content;
        hpkcs7_buffer_init(&content);
        if(prepend)
        {
            status=hpkcs7_buffer_append(&content,&zero,1U);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(&content,public_y+offset,public_y_length-offset);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&integer,0x02,content.data,content.length);
        }
        hpkcs7_buffer_free(&content);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_spki_build_simple(hpkcs7_enc_oid_dh_public_number,sizeof(hpkcs7_enc_oid_dh_public_number),integer.data,integer.length,output,limits);
    }
    hpkcs7_buffer_free(&integer);
    return status;
}

static hpkcs7_status_t hpkcs7_spki_build_gost(const uint8_t *public_key,size_t public_key_length,hgost_curve_id_t curve_id,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    const hgost_curve_t *curve=hgost_curve_get(curve_id);
    if((curve==NULL) || (curve->bytes!=32U && curve->bytes!=64U) || (public_key_length!=2U*curve->bytes)
            || (public_key==NULL) || (curve->oid==NULL) || (curve->oid_length==0U))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    const uint8_t *oid=(curve->bytes==32U)?hpkcs7_enc_oid_gost256:hpkcs7_enc_oid_gost512;
    size_t oid_length=(curve->bytes==32U)?sizeof(hpkcs7_enc_oid_gost256):sizeof(hpkcs7_enc_oid_gost512);
    hpkcs7_buffer_t params;
    hpkcs7_buffer_t octets;
    hpkcs7_buffer_init(&params);
    hpkcs7_buffer_init(&octets);
    hpkcs7_status_t status=hpkcs7_buffer_append_oid(&params,curve->oid,curve->oid_length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&octets,0x04,public_key,public_key_length);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_spki_build(oid,oid_length,params.data,params.length,octets.data,octets.length,output,limits);
    }
    hpkcs7_buffer_free(&params);
    hpkcs7_buffer_free(&octets);
    return status;
}

static bool hpkcs7_spki_public_keys_equal(const hpkcs7_spki_info_t *left,const hpkcs7_spki_info_t *right)
{
    if((left==NULL) || (right==NULL) || (left->type!=right->type))
    {
        return false;
    }
    if(left->type==HPKCS7_SPKI_EC)
    {
        if((left->ec_curve!=right->ec_curve) || (left->ec_curve==HX509_EC_CURVE_UNKNOWN))
        {
            return false;
        }
        uint8_t left_compressed[160];
        uint8_t right_compressed[160];
        size_t left_length=sizeof(left_compressed);
        size_t right_length=sizeof(right_compressed);
        if(!hpkcs7_ec_normalize_peer(left->ec_curve,left->key_bytes,left->key_length,left_compressed,&left_length)
                || !hpkcs7_ec_normalize_peer(right->ec_curve,right->key_bytes,right->key_length,right_compressed,&right_length))
        {
            return false;
        }
        return (left_length==right_length) && (memcmp(left_compressed,right_compressed,left_length)==0);
    }
    if(left->type==HPKCS7_SPKI_DH)
    {
        size_t left_offset=0;
        size_t right_offset=0;
        while((left_offset<left->key_length) && (left->key_bytes[left_offset]==0U))
        {
            left_offset++;
        }
        while((right_offset<right->key_length) && (right->key_bytes[right_offset]==0U))
        {
            right_offset++;
        }
        size_t left_length=left->key_length-left_offset;
        size_t right_length=right->key_length-right_offset;
        return (left_length==right_length) && (left_length>0U)
               && (memcmp(left->key_bytes+left_offset,right->key_bytes+right_offset,left_length)==0);
    }
    if(left->type==HPKCS7_SPKI_GOST)
    {
        if(left->gost_curve!=right->gost_curve)
        {
            return false;
        }
    }
    return (left->key_length==right->key_length) && (left->key_length>0U)
           && (memcmp(left->key_bytes,right->key_bytes,left->key_length)==0);
}

static bool hpkcs7_originator_certificate_matches_spki(const uint8_t *certificate,size_t certificate_length,const hpkcs7_buffer_t *originator_spki,const hpkcs7_limits_t *limits)
{
    if((certificate==NULL) || (certificate_length==0U) || (originator_spki==NULL)
            || (originator_spki->data==NULL) || (originator_spki->length==0U))
    {
        return false;
    }
    hpkcs7_certificate_info_t info;
    if(hpkcs7_internal_parse_certificate(certificate,certificate_length,limits,&info)!=HPKCS7_OK)
    {
        return false;
    }
    hpkcs7_spki_info_t certificate_spki;
    hpkcs7_spki_info_t originator;
    if((hpkcs7_parse_spki(info.subject_public_key_info,info.subject_public_key_info_length,limits,&certificate_spki)!=HPKCS7_OK)
            || (hpkcs7_parse_spki(originator_spki->data,originator_spki->length,limits,&originator)!=HPKCS7_OK))
    {
        hsecure_zero(&certificate_spki,sizeof(certificate_spki));
        hsecure_zero(&originator,sizeof(originator));
        return false;
    }
    bool equal=hpkcs7_spki_public_keys_equal(&certificate_spki,&originator);
    hsecure_zero(&certificate_spki,sizeof(certificate_spki));
    hsecure_zero(&originator,sizeof(originator));
    return equal;
}

/* 密钥包装与派生 */

static hpkcs7_status_t hpkcs7_wrap_cek(const hpkcs7_key_wrap_info_t *wrap,const uint8_t *kek,size_t kek_length,const uint8_t *cek,size_t cek_length,uint8_t **output,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((wrap==NULL) || (kek==NULL) || (cek==NULL) || (cek_length==0U) || (output==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *output=NULL;
    *output_length=0;
    if(kek_length!=wrap->key_length)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    bool pad=(wrap->algorithm==HPKCS7_KEY_WRAP_AES128_PAD)||(wrap->algorithm==HPKCS7_KEY_WRAP_AES192_PAD)||(wrap->algorithm==HPKCS7_KEY_WRAP_AES256_PAD);
    size_t capacity=0;
    if(pad)
    {
        size_t blocks=(cek_length+7U)/8U;
        if(!hpkcs7_size_add(8U,blocks*8U,&capacity))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    else
    {
        if((cek_length<16U) || ((cek_length%8U)!=0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(!hpkcs7_size_add(cek_length,8U,&capacity))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    if((capacity>limits->max_encrypted_key_length) || (capacity>limits->max_content_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *result=(uint8_t *)hmalloc(capacity);
    if(result==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(result,0,capacity);
    size_t length=capacity;
    int status=pad?haes_wrap_pad_key(kek,(int)(kek_length*8U),cek,cek_length,result,&length)
                  :haes_wrap_key(kek,(int)(kek_length*8U),cek,cek_length,result,&length);
    if((status!=0) || (length==0U) || (length>capacity))
    {
        hsecure_zero(result,capacity);
        hfree(result);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    *output=result;
    *output_length=length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_unwrap_cek(const hpkcs7_key_wrap_info_t *wrap,const uint8_t *kek,size_t kek_length,const uint8_t *wrapped,size_t wrapped_length,uint8_t *cek,size_t cek_capacity,size_t *cek_length)
{
    if((wrap==NULL) || (kek==NULL) || (wrapped==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    if(kek_length!=wrap->key_length)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    bool pad=(wrap->algorithm==HPKCS7_KEY_WRAP_AES128_PAD)||(wrap->algorithm==HPKCS7_KEY_WRAP_AES192_PAD)||(wrap->algorithm==HPKCS7_KEY_WRAP_AES256_PAD);
    uint8_t *result=(uint8_t *)hmalloc(wrapped_length);
    if(result==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(result,0,wrapped_length);
    size_t length=wrapped_length;
    int status=pad?haes_unwrap_pad_key(kek,(int)(kek_length*8U),wrapped,wrapped_length,result,&length)
                  :haes_unwrap_key(kek,(int)(kek_length*8U),wrapped,wrapped_length,result,&length);
    if((status!=0) || (length==0U) || (length>cek_capacity))
    {
        hsecure_zero(result,wrapped_length);
        hfree(result);
        hsecure_zero(cek,cek_capacity);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    memcpy(cek,result,length);
    *cek_length=length;
    hsecure_zero(result,wrapped_length);
    hfree(result);
    return HPKCS7_OK;
}

typedef struct
{
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t shared_secret_bytes;
    uint32_t hsm_variant;
} hpkcs7_kem_params_t;

static bool hpkcs7_kem_params(hpkcs7_kem_algorithm_t kem,hpkcs7_kem_params_t *params)
{
    if(params==NULL)
    {
        return false;
    }
    memset(params,0,sizeof(*params));
    switch(kem)
    {
    case HPKCS7_KEM_ALGORITHM_ML_KEM_512:
        params->public_key_bytes=HMLKEM512_PUBLIC_KEY_BYTES;
        params->secret_key_bytes=HMLKEM512_SECRET_KEY_BYTES;
        params->ciphertext_bytes=HMLKEM512_CIPHERTEXT_BYTES;
        params->shared_secret_bytes=HMLKEM512_SHARED_SECRET_BYTES;
        params->hsm_variant=HHSM_MLKEM_512;
        return true;
    case HPKCS7_KEM_ALGORITHM_ML_KEM_768:
        params->public_key_bytes=HMLKEM768_PUBLIC_KEY_BYTES;
        params->secret_key_bytes=HMLKEM768_SECRET_KEY_BYTES;
        params->ciphertext_bytes=HMLKEM768_CIPHERTEXT_BYTES;
        params->shared_secret_bytes=HMLKEM768_SHARED_SECRET_BYTES;
        params->hsm_variant=HHSM_MLKEM_768;
        return true;
    case HPKCS7_KEM_ALGORITHM_ML_KEM_1024:
        params->public_key_bytes=HMLKEM1024_PUBLIC_KEY_BYTES;
        params->secret_key_bytes=HMLKEM1024_SECRET_KEY_BYTES;
        params->ciphertext_bytes=HMLKEM1024_CIPHERTEXT_BYTES;
        params->shared_secret_bytes=HMLKEM1024_SHARED_SECRET_BYTES;
        params->hsm_variant=HHSM_MLKEM_1024;
        return true;
    default:
        return false;
    }
}

static hpkcs7_status_t hpkcs7_build_kem_other_info(const hpkcs7_algorithm_identifier_t *wrap,uint32_t kek_length,const uint8_t *ukm,size_t ukm_length,bool include_ukm,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    if((wrap==NULL) || (output==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((kek_length==0U) || (kek_length>65535U))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(include_ukm && (ukm_length>0U) && (ukm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(ukm_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *wrap_der=NULL;
    size_t wrap_der_length=0;
    hpkcs7_status_t status=hpkcs7_env_algorithm_to_der(wrap,limits,&wrap_der,&wrap_der_length);
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(&content,wrap_der,wrap_der_length);
    }
    if(wrap_der!=NULL)
    {
        hsecure_zero(wrap_der,wrap_der_length);
        hfree(wrap_der);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_integer(&content,kek_length);
    }
    if((status==HPKCS7_OK) && include_ukm)
    {
        hpkcs7_buffer_t octet;
        hpkcs7_buffer_init(&octet);
        status=hpkcs7_buffer_append_tlv(&octet,0x04,ukm,ukm_length);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&content,0xA0,octet.data,octet.length);
        }
        hpkcs7_buffer_free(&octet);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_build_ecdh_shared_info(const hpkcs7_key_wrap_info_t *wrap,const uint8_t *ukm,size_t ukm_length,size_t kek_length,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    if((wrap==NULL) || (output==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_algorithm_identifier_t wrap_alg;
    hpkcs7_algorithm_identifier_init(&wrap_alg);
    hpkcs7_status_t status=hpkcs7_internal_build_key_wrap_algorithm(wrap->algorithm,limits,&wrap_alg);
    size_t wrap_der_length=0;
    uint8_t *wrap_der=NULL;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_encode(&wrap_alg,NULL,0,&wrap_der_length,limits);
    }
    if(status==HPKCS7_OK)
    {
        wrap_der=(uint8_t *)hmalloc(wrap_der_length);
        if(wrap_der==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            size_t encoded_length=wrap_der_length;
            status=hpkcs7_algorithm_identifier_encode(&wrap_alg,wrap_der,wrap_der_length,&encoded_length,limits);
            wrap_der_length=encoded_length;
        }
    }
    hpkcs7_algorithm_identifier_free(&wrap_alg);
    if(status!=HPKCS7_OK)
    {
        if(wrap_der!=NULL)
        {
            hsecure_zero(wrap_der,wrap_der_length);
            hfree(wrap_der);
        }
        return status;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    status=hpkcs7_buffer_append(&content,wrap_der,wrap_der_length);
    hsecure_zero(wrap_der,wrap_der_length);
    hfree(wrap_der);
    if((status==HPKCS7_OK) && (ukm_length>0U))
    {
        if(ukm==NULL)
        {
            status=HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        else if(ukm_length>limits->max_content_length)
        {
            status=HPKCS7_ERROR_TOO_LARGE;
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_buffer_t octet;
            hpkcs7_buffer_init(&octet);
            status=hpkcs7_buffer_append_tlv(&octet,0x04,ukm,ukm_length);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&content,0xA0,octet.data,octet.length);
            }
            hpkcs7_buffer_free(&octet);
        }
    }
    if(status==HPKCS7_OK)
    {
        if(kek_length>(SIZE_MAX/8U))
        {
            status=HPKCS7_ERROR_TOO_LARGE;
        }
        else
        {
            uint32_t bits=(uint32_t)(kek_length*8U);
            uint8_t length_bytes[4];
            length_bytes[0]=(uint8_t)(bits>>24);
            length_bytes[1]=(uint8_t)(bits>>16);
            length_bytes[2]=(uint8_t)(bits>>8);
            length_bytes[3]=(uint8_t)bits;
            hpkcs7_buffer_t octet;
            hpkcs7_buffer_init(&octet);
            status=hpkcs7_buffer_append_tlv(&octet,0x04,length_bytes,sizeof(length_bytes));
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&content,0xA2,octet.data,octet.length);
            }
            hpkcs7_buffer_free(&octet);
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_derive_agreement_kek(const hpkcs7_key_agreement_scheme_t *scheme,const uint8_t *ukm,size_t ukm_length,const uint8_t *shared,size_t shared_length,bool allow_weak,uint8_t *kek,size_t kek_length,const hpkcs7_limits_t *limits)
{
    if((scheme==NULL) || (shared==NULL) || (shared_length==0U) || (kek==NULL) || (kek_length==0U) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(scheme->is_hpke)
    {
        if(shared_length<kek_length)
        {
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        memcpy(kek,shared,kek_length);
        return HPKCS7_OK;
    }
    if(scheme->is_kem)
    {
        hpkcs7_status_t status=hpkcs7_digest_weak_check(scheme->hash,allow_weak);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        hhkdf_hash_t hash=HHKDF_HASH_SHA256;
        if((!hpkcs7_hkdf_hash_from_digest(scheme->hash,&hash))
                || (hx963kdf(hash,shared,shared_length,NULL,0U,kek,kek_length)!=0))
        {
            hsecure_zero(kek,kek_length);
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        return HPKCS7_OK;
    }
    if(scheme->is_gost)
    {
        if(shared_length<kek_length)
        {
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        memcpy(kek,shared,kek_length);
        return HPKCS7_OK;
    }
    if(scheme->is_ecdh || scheme->is_dh)
    {
        hpkcs7_status_t status=hpkcs7_digest_weak_check(scheme->hash,allow_weak);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    hhkdf_hash_t hash=HHKDF_HASH_SHA256;
    if(!hpkcs7_hkdf_hash_from_digest(scheme->hash,&hash))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(scheme->is_ecdh)
    {
        hpkcs7_buffer_t shared_info;
        hpkcs7_buffer_init(&shared_info);
        hpkcs7_status_t status=hpkcs7_build_ecdh_shared_info(&scheme->wrap,ukm,ukm_length,scheme->wrap.key_length,&shared_info,limits);
        if(status==HPKCS7_OK)
        {
            if(scheme->is_hkdf)
            {
                if(hhkdf(hash,(ukm_length>0U)?ukm:NULL,ukm_length,shared,shared_length,shared_info.data,shared_info.length,kek,kek_length)!=0)
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
            }
            else
            {
                if(hx963kdf(hash,shared,shared_length,shared_info.data,shared_info.length,kek,kek_length)!=0)
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
            }
        }
        hpkcs7_buffer_free(&shared_info);
        if(status!=HPKCS7_OK)
        {
            hsecure_zero(kek,kek_length);
        }
        return status;
    }
    if(scheme->is_dh)
    {
        hx942kdf_key_algorithm_t alg=HX942KDF_KEY_ALGORITHM_AES128_WRAP;
        switch(scheme->wrap.algorithm)
        {
        case HPKCS7_KEY_WRAP_AES128: alg=HX942KDF_KEY_ALGORITHM_AES128_WRAP; break;
        case HPKCS7_KEY_WRAP_AES192: alg=HX942KDF_KEY_ALGORITHM_AES192_WRAP; break;
        case HPKCS7_KEY_WRAP_AES256: alg=HX942KDF_KEY_ALGORITHM_AES256_WRAP; break;
        default: return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(hx942kdf(hash,alg,shared,shared_length,(ukm_length>0U)?ukm:NULL,ukm_length,NULL,0U,NULL,0U,NULL,0U,true,kek,kek_length)!=0)
        {
            hsecure_zero(kek,kek_length);
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
}

typedef struct
{
    bool kdf3;
    hx509_digest_algorithm_t hash;
    hpkcs7_key_wrap_info_t wrap;
} hpkcs7_rsa_kem_scheme_t;

static hpkcs7_status_t hpkcs7_parse_rsa_kem_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_rsa_kem_scheme_t *scheme)
{
    if((algorithm==NULL) || (scheme==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    memset(scheme,0,sizeof(*scheme));
    if(!hpkcs7_alg_oid_equals(algorithm,hpkcs7_env_oid_rsa_kem,sizeof(hpkcs7_env_oid_rsa_kem)))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(!algorithm->has_parameters || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t sequence;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,algorithm->parameters,algorithm->parameters_length,0,&sequence,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=algorithm->parameters_length)
            || !hpkcs7_tlv_is_universal(&sequence,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,sequence.value,sequence.value_length,1);
    hpkcs7_tlv_t kem_tlv;
    hpkcs7_tlv_t dem_tlv;
    if((hpkcs7_cursor_next(&cursor,&kem_tlv)!=HPKCS7_OK)
            || (hpkcs7_cursor_next(&cursor,&dem_tlv)!=HPKCS7_OK)
            || hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_algorithm_identifier_t kem_alg;
    hpkcs7_algorithm_identifier_init(&kem_alg);
    status=hpkcs7_algorithm_identifier_parse(kem_tlv.raw,kem_tlv.length,&kem_alg,&effective);
    if((status==HPKCS7_OK) && !hpkcs7_alg_oid_equals(&kem_alg,hpkcs7_env_oid_kem_rsa,sizeof(hpkcs7_env_oid_kem_rsa)))
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if((status==HPKCS7_OK) && (!kem_alg.has_parameters || (kem_alg.parameters==NULL) || (kem_alg.parameters_length==0)))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_tlv_t kem_params;
        size_t kem_consumed=0;
        status=hpkcs7_read_der_shallow(&state,kem_alg.parameters,kem_alg.parameters_length,0,&kem_params,&kem_consumed);
        if((status!=HPKCS7_OK) || (kem_consumed!=kem_alg.parameters_length)
                || !hpkcs7_tlv_is_universal(&kem_params,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_cursor_t kcursor;
            hpkcs7_cursor_init(&kcursor,&state,kem_params.value,kem_params.value_length,2);
            hpkcs7_tlv_t kdf_tlv;
            hpkcs7_tlv_t len_tlv;
            if((hpkcs7_cursor_next(&kcursor,&kdf_tlv)!=HPKCS7_OK)
                    || (hpkcs7_cursor_next(&kcursor,&len_tlv)!=HPKCS7_OK)
                    || hpkcs7_cursor_has_more(&kcursor))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            hpkcs7_algorithm_identifier_t kdf_alg;
            hpkcs7_algorithm_identifier_init(&kdf_alg);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_algorithm_identifier_parse(kdf_tlv.raw,kdf_tlv.length,&kdf_alg,&effective);
            }
            if(status==HPKCS7_OK)
            {
                static const uint8_t kdf2_oid[]={0x2B,0x81,0x05,0x10,0x86,0x48,0x09,0x2C,0x01,0x01};
                static const uint8_t kdf3_oid[]={0x2B,0x81,0x05,0x10,0x86,0x48,0x09,0x2C,0x01,0x02};
                if(hpkcs7_alg_oid_equals(&kdf_alg,kdf2_oid,sizeof(kdf2_oid)))
                {
                    scheme->kdf3=false;
                }
                else if(hpkcs7_alg_oid_equals(&kdf_alg,kdf3_oid,sizeof(kdf3_oid)))
                {
                    scheme->kdf3=true;
                }
                else
                {
                    status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                }
            }
            if((status==HPKCS7_OK) && (!kdf_alg.has_parameters || (kdf_alg.parameters==NULL) || (kdf_alg.parameters_length==0)))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                hpkcs7_algorithm_identifier_t hash_alg;
                hpkcs7_algorithm_identifier_init(&hash_alg);
                status=hpkcs7_algorithm_identifier_parse(kdf_alg.parameters,kdf_alg.parameters_length,&hash_alg,&effective);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_internal_validate_digest_algorithm(&hash_alg,&effective,&scheme->hash);
                    if((status==HPKCS7_OK) && ((scheme->hash==HX509_DIGEST_ALGORITHM_SHA1)
                            || (scheme->hash==HX509_DIGEST_ALGORITHM_SHA224)
                            || (scheme->hash==HX509_DIGEST_ALGORITHM_SHA256)
                            || (scheme->hash==HX509_DIGEST_ALGORITHM_SHA384)
                            || (scheme->hash==HX509_DIGEST_ALGORITHM_SHA512)))
                    {
                        /* 支持的摘要 */
                    }
                    else
                    {
                        status=(status==HPKCS7_OK)?HPKCS7_ERROR_UNSUPPORTED_ALGORITHM:status;
                    }
                }
                hpkcs7_algorithm_identifier_free(&hash_alg);
            }
            hpkcs7_algorithm_identifier_free(&kdf_alg);
            if(status==HPKCS7_OK)
            {
                if(!hpkcs7_tlv_is_universal(&len_tlv,HASN1_BER_TYPE_TAG_INTEGER,false))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                uint32_t key_length=0;
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_integer_tlv_to_u32(&len_tlv,&key_length);
                    if((status==HPKCS7_OK) && ((key_length==0U) || (key_length>effective.max_encrypted_key_length)))
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    hpkcs7_algorithm_identifier_t dem_alg;
                    hpkcs7_algorithm_identifier_init(&dem_alg);
                    status=hpkcs7_algorithm_identifier_parse(dem_tlv.raw,dem_tlv.length,&dem_alg,&effective);
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_internal_resolve_key_wrap_algorithm(&dem_alg,&effective,&scheme->wrap);
                    }
                    hpkcs7_algorithm_identifier_free(&dem_alg);
                    if((status==HPKCS7_OK) && (scheme->wrap.key_length!=key_length))
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                }
            }
        }
    }
    hpkcs7_algorithm_identifier_free(&kem_alg);
    return status;
}

static hpkcs7_status_t hpkcs7_build_rsa_kem_algorithm(bool kdf3,hx509_digest_algorithm_t hash,hpkcs7_key_wrap_algorithm_t wrap,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if(algorithm==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hx509_digest_algorithm_t supported[]={HX509_DIGEST_ALGORITHM_SHA1,HX509_DIGEST_ALGORITHM_SHA224,HX509_DIGEST_ALGORITHM_SHA256,HX509_DIGEST_ALGORITHM_SHA384,HX509_DIGEST_ALGORITHM_SHA512};
    bool hash_ok=false;
    for(size_t i=0; i<sizeof(supported)/sizeof(supported[0]); i++)
    {
        if(supported[i]==hash)
        {
            hash_ok=true;
            break;
        }
    }
    if(!hash_ok)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    hpkcs7_key_wrap_info_t wrap_info;
    hpkcs7_algorithm_identifier_t wrap_alg;
    hpkcs7_algorithm_identifier_init(&wrap_alg);
    hpkcs7_status_t status=hpkcs7_internal_build_key_wrap_algorithm(wrap,limits,&wrap_alg);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&wrap_alg,limits,&wrap_info);
    }
    size_t wrap_alg_length=0;
    uint8_t *wrap_alg_der=NULL;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_encode(&wrap_alg,NULL,0,&wrap_alg_length,limits);
    }
    if(status==HPKCS7_OK)
    {
        wrap_alg_der=(uint8_t *)hmalloc(wrap_alg_length);
        if(wrap_alg_der==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            size_t encoded_length=wrap_alg_length;
            status=hpkcs7_algorithm_identifier_encode(&wrap_alg,wrap_alg_der,wrap_alg_length,&encoded_length,limits);
            wrap_alg_length=encoded_length;
        }
    }
    hpkcs7_algorithm_identifier_free(&wrap_alg);
    if(status!=HPKCS7_OK)
    {
        if(wrap_alg_der!=NULL)
        {
            hsecure_zero(wrap_alg_der,wrap_alg_length);
            hfree(wrap_alg_der);
        }
        return status;
    }
    hpkcs7_algorithm_identifier_t hash_alg;
    hpkcs7_algorithm_identifier_init(&hash_alg);
    const uint8_t *hash_oid=hpkcs7_internal_digest_oid(hash,NULL);
    size_t hash_oid_length=0;
    if(hash_oid!=NULL)
    {
        hash_oid=hpkcs7_internal_digest_oid(hash,&hash_oid_length);
    }
    if((hash_oid==NULL) || (hash_oid_length==0U))
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_set(&hash_alg,hash_oid,hash_oid_length,NULL,0U,limits);
    }
    size_t hash_alg_length=0;
    uint8_t *hash_alg_der=NULL;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_encode(&hash_alg,NULL,0,&hash_alg_length,limits);
    }
    if(status==HPKCS7_OK)
    {
        hash_alg_der=(uint8_t *)hmalloc(hash_alg_length);
        if(hash_alg_der==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            size_t encoded_length=hash_alg_length;
            status=hpkcs7_algorithm_identifier_encode(&hash_alg,hash_alg_der,hash_alg_length,&encoded_length,limits);
            hash_alg_length=encoded_length;
        }
    }
    hpkcs7_algorithm_identifier_free(&hash_alg);
    static const uint8_t kdf2_oid[]={0x2B,0x81,0x05,0x10,0x86,0x48,0x09,0x2C,0x01,0x01};
    static const uint8_t kdf3_oid[]={0x2B,0x81,0x05,0x10,0x86,0x48,0x09,0x2C,0x01,0x02};
    hpkcs7_algorithm_identifier_t kdf_alg;
    hpkcs7_algorithm_identifier_init(&kdf_alg);
    if(status==HPKCS7_OK)
    {
        const uint8_t *kdf_oid=kdf3?kdf3_oid:kdf2_oid;
        size_t kdf_oid_length=kdf3?sizeof(kdf3_oid):sizeof(kdf2_oid);
        status=hpkcs7_algorithm_identifier_set(&kdf_alg,kdf_oid,kdf_oid_length,hash_alg_der,hash_alg_length,limits);
    }
    if(hash_alg_der!=NULL)
    {
        hsecure_zero(hash_alg_der,hash_alg_length);
        hfree(hash_alg_der);
    }
    size_t kdf_alg_length=0;
    uint8_t *kdf_alg_der=NULL;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_encode(&kdf_alg,NULL,0,&kdf_alg_length,limits);
    }
    if(status==HPKCS7_OK)
    {
        kdf_alg_der=(uint8_t *)hmalloc(kdf_alg_length);
        if(kdf_alg_der==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            size_t encoded_length=kdf_alg_length;
            status=hpkcs7_algorithm_identifier_encode(&kdf_alg,kdf_alg_der,kdf_alg_length,&encoded_length,limits);
            kdf_alg_length=encoded_length;
        }
    }
    hpkcs7_algorithm_identifier_free(&kdf_alg);
    hpkcs7_buffer_t kem_params;
    hpkcs7_buffer_init(&kem_params);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(&kem_params,kdf_alg_der,kdf_alg_length);
    }
    if(kdf_alg_der!=NULL)
    {
        hsecure_zero(kdf_alg_der,kdf_alg_length);
        hfree(kdf_alg_der);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_integer(&kem_params,wrap_info.key_length);
    }
    hpkcs7_buffer_t kem_params_seq;
    hpkcs7_buffer_init(&kem_params_seq);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&kem_params_seq,0x30,kem_params.data,kem_params.length);
    }
    hpkcs7_buffer_free(&kem_params);
    hpkcs7_algorithm_identifier_t kem_alg;
    hpkcs7_algorithm_identifier_init(&kem_alg);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_set(&kem_alg,hpkcs7_env_oid_kem_rsa,sizeof(hpkcs7_env_oid_kem_rsa),kem_params_seq.data,kem_params_seq.length,limits);
    }
    hpkcs7_buffer_free(&kem_params_seq);
    size_t kem_alg_length=0;
    uint8_t *kem_alg_der=NULL;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_encode(&kem_alg,NULL,0,&kem_alg_length,limits);
    }
    if(status==HPKCS7_OK)
    {
        kem_alg_der=(uint8_t *)hmalloc(kem_alg_length);
        if(kem_alg_der==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            size_t encoded_length=kem_alg_length;
            status=hpkcs7_algorithm_identifier_encode(&kem_alg,kem_alg_der,kem_alg_length,&encoded_length,limits);
            kem_alg_length=encoded_length;
        }
    }
    hpkcs7_algorithm_identifier_free(&kem_alg);
    hpkcs7_buffer_t hybrid;
    hpkcs7_buffer_init(&hybrid);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(&hybrid,kem_alg_der,kem_alg_length);
    }
    if(kem_alg_der!=NULL)
    {
        hsecure_zero(kem_alg_der,kem_alg_length);
        hfree(kem_alg_der);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(&hybrid,wrap_alg_der,wrap_alg_length);
    }
    if(wrap_alg_der!=NULL)
    {
        hsecure_zero(wrap_alg_der,wrap_alg_length);
        hfree(wrap_alg_der);
    }
    hpkcs7_buffer_t hybrid_seq;
    hpkcs7_buffer_init(&hybrid_seq);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&hybrid_seq,0x30,hybrid.data,hybrid.length);
    }
    hpkcs7_buffer_free(&hybrid);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_set(algorithm,hpkcs7_env_oid_rsa_kem,sizeof(hpkcs7_env_oid_rsa_kem),hybrid_seq.data,hybrid_seq.length,limits);
    }
    hpkcs7_buffer_free(&hybrid_seq);
    return status;
}

/* 接收者配置转换为RecipientInfo */

static hpkcs7_status_t hpkcs7_recipient_identifier_clone(hpkcs7_recipient_identifier_t *destination,const hpkcs7_recipient_identifier_t *source,const hpkcs7_limits_t *limits)
{
    if((destination==NULL) || (source==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_recipient_identifier_init(destination);
    destination->type=source->type;
    hpkcs7_status_t status=HPKCS7_OK;
    if(source->type==HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL)
    {
        if((source->issuer==NULL) || (source->issuer_length==0U) || (source->serial_number==NULL) || (source->serial_number_length==0U))
        {
            return HPKCS7_ERROR_MISSING;
        }
        if((source->issuer_length>limits->max_content_length) || (source->serial_number_length>limits->max_content_length))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_alloc_copy(source->issuer,source->issuer_length,&destination->issuer);
        if(status==HPKCS7_OK)
        {
            destination->issuer_length=source->issuer_length;
            status=hpkcs7_alloc_copy(source->serial_number,source->serial_number_length,&destination->serial_number);
            if(status==HPKCS7_OK)
            {
                destination->serial_number_length=source->serial_number_length;
            }
        }
    }
    else if(source->type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
    {
        if((source->subject_key_identifier==NULL) || (source->subject_key_identifier_length==0U))
        {
            return HPKCS7_ERROR_MISSING;
        }
        if(source->subject_key_identifier_length>limits->max_content_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_alloc_copy(source->subject_key_identifier,source->subject_key_identifier_length,&destination->subject_key_identifier);
        if(status==HPKCS7_OK)
        {
            destination->subject_key_identifier_length=source->subject_key_identifier_length;
        }
        if((status==HPKCS7_OK) && source->has_date)
        {
            if((source->date==NULL) || (source->date_length==0U))
            {
                status=HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            else
            {
                status=hpkcs7_alloc_copy(source->date,source->date_length,&destination->date);
                if(status==HPKCS7_OK)
                {
                    destination->date_length=source->date_length;
                    destination->has_date=true;
                }
            }
        }
        if((status==HPKCS7_OK) && source->has_other)
        {
            if((source->other==NULL) || (source->other_length==0U))
            {
                status=HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            else
            {
                status=hpkcs7_alloc_copy(source->other,source->other_length,&destination->other);
                if(status==HPKCS7_OK)
                {
                    destination->other_length=source->other_length;
                    destination->has_other=true;
                }
            }
        }
    }
    else
    {
        status=HPKCS7_ERROR_UNSUPPORTED;
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_identifier_free(destination);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_recipient_encrypt_prepare(const hpkcs7_recipient_encrypt_params_t *rp,const hpkcs7_limits_t *limits,const uint8_t **spki,size_t *spki_length,hpkcs7_recipient_identifier_t *rid)
{
    if((rp==NULL) || (limits==NULL) || (spki==NULL) || (spki_length==NULL) || (rid==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *spki=NULL;
    *spki_length=0;
    hpkcs7_recipient_identifier_init(rid);
    if((rp->certificate!=NULL) || (rp->certificate_length!=0U))
    {
        if((rp->certificate==NULL) || (rp->certificate_length==0U))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        hpkcs7_certificate_info_t info;
        hpkcs7_status_t status=hpkcs7_internal_parse_certificate(rp->certificate,rp->certificate_length,limits,&info);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_CERTIFICATE;
        }
        *spki=info.subject_public_key_info;
        *spki_length=info.subject_public_key_info_length;
        if(rp->use_subject_key_identifier && info.has_subject_key_identifier
                && (info.subject_key_identifier!=NULL) && (info.subject_key_identifier_length>0U))
        {
            if(info.subject_key_identifier_length>limits->max_content_length)
            {
                return HPKCS7_ERROR_TOO_LARGE;
            }
            status=hpkcs7_alloc_copy(info.subject_key_identifier,info.subject_key_identifier_length,&rid->subject_key_identifier);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_recipient_identifier_free(rid);
                return status;
            }
            rid->subject_key_identifier_length=info.subject_key_identifier_length;
            rid->type=HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        }
        else
        {
            status=hpkcs7_alloc_copy(info.issuer,info.issuer_length,&rid->issuer);
            if(status==HPKCS7_OK)
            {
                rid->issuer_length=info.issuer_length;
                status=hpkcs7_alloc_copy(info.serial_number,info.serial_number_length,&rid->serial_number);
                if(status==HPKCS7_OK)
                {
                    rid->serial_number_length=info.serial_number_length;
                }
            }
            if(status!=HPKCS7_OK)
            {
                hpkcs7_recipient_identifier_free(rid);
                return status;
            }
            rid->type=HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL;
        }
    }
    else
    {
        if((rp->subject_public_key_info==NULL) || (rp->subject_public_key_info_length==0U)
                || (rp->recipient_identifier==NULL))
        {
            hpkcs7_recipient_identifier_free(rid);
            return HPKCS7_ERROR_MISSING;
        }
        *spki=rp->subject_public_key_info;
        *spki_length=rp->subject_public_key_info_length;
        hpkcs7_status_t status=hpkcs7_recipient_identifier_clone(rid,rp->recipient_identifier,limits);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    if((*spki==NULL) || (*spki_length==0U))
    {
        hpkcs7_recipient_identifier_free(rid);
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_recipient_encrypt_key_trans(const hpkcs7_recipient_encrypt_params_t *rp,const uint8_t *cek,size_t cek_length,bool allow_weak,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info)
{
    const uint8_t *spki_data=NULL;
    size_t spki_length=0;
    hpkcs7_key_trans_recipient_info_t *kt=&info->content.key_trans;
    info->type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
    hpkcs7_status_t status=hpkcs7_recipient_encrypt_prepare(rp,limits,&spki_data,&spki_length,&kt->rid);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    hpkcs7_spki_info_t spki;
    status=hpkcs7_parse_spki(spki_data,spki_length,limits,&spki);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    if(spki.type!=HPKCS7_SPKI_RSA)
    {
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    kt->version=(kt->rid.type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)?2U:0U;
    uint8_t *encrypted_key=NULL;
    size_t encrypted_key_length=0;
    hpkcs7_key_encapsulation_t algorithm=rp->key_encapsulation;
    if(algorithm==HPKCS7_KEY_ENCAPSULATION_RSA_PKCS1_V1_5)
    {
        static const uint8_t der_null[]={0x05,0x00};
        status=hpkcs7_algorithm_identifier_set(&kt->key_encryption_algorithm,hpkcs7_env_oid_rsa_encryption,sizeof(hpkcs7_env_oid_rsa_encryption),der_null,sizeof(der_null),limits);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_rsa_pkcs1_encrypt(&spki.rsa,cek,cek_length,&encrypted_key,&encrypted_key_length,limits);
        }
    }
    else if(algorithm==HPKCS7_KEY_ENCAPSULATION_RSA_OAEP)
    {
        hx509_digest_algorithm_t hash=(rp->hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?HX509_DIGEST_ALGORITHM_SHA256:rp->hash_algorithm;
        hx509_digest_algorithm_t mgf=(rp->mgf_hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?hash:rp->mgf_hash_algorithm;
        status=hpkcs7_digest_weak_check(hash,allow_weak);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_digest_weak_check(mgf,allow_weak);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_internal_build_oaep_algorithm(hash,mgf,rp->label,rp->label_length,limits,&kt->key_encryption_algorithm);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_rsa_oaep_encrypt(&spki.rsa,hash,mgf,rp->label,rp->label_length,cek,cek_length,&encrypted_key,&encrypted_key_length,limits);
        }
    }
    else if(algorithm==HPKCS7_KEY_ENCAPSULATION_RSA_RSASVE)
    {
        hx509_digest_algorithm_t hash=(rp->hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?HX509_DIGEST_ALGORITHM_SHA256:rp->hash_algorithm;
        hhkdf_hash_t kdf_hash=HHKDF_HASH_SHA256;
        status=hpkcs7_digest_weak_check(hash,allow_weak);
        if((status==HPKCS7_OK) && !hpkcs7_hkdf_hash_from_digest(hash,&kdf_hash))
        {
            status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        hpkcs7_key_wrap_algorithm_t wrap_algorithm=rp->key_wrap_algorithm;
        if(wrap_algorithm==HPKCS7_KEY_WRAP_AUTO)
        {
            wrap_algorithm=HPKCS7_KEY_WRAP_AES128;
        }
        hpkcs7_key_wrap_info_t wrap_info;
        hpkcs7_algorithm_identifier_t wrap_alg;
        hpkcs7_algorithm_identifier_init(&wrap_alg);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_internal_build_key_wrap_algorithm(wrap_algorithm,limits,&wrap_alg);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_internal_resolve_key_wrap_algorithm(&wrap_alg,limits,&wrap_info);
        }
        hpkcs7_algorithm_identifier_free(&wrap_alg);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_build_rsa_kem_algorithm(true,hash,wrap_algorithm,limits,&kt->key_encryption_algorithm);
        }
        if(status==HPKCS7_OK)
        {
            uint8_t *kem_ciphertext=NULL;
            size_t kem_ciphertext_length=0;
            uint8_t shared[HRSA_KEM_MAX_KEY_BYTES];
            memset(shared,0,sizeof(shared));
            size_t shared_length=sizeof(shared);
            status=hpkcs7_rsa_kem_encapsulate(&spki.rsa,&kem_ciphertext,&kem_ciphertext_length,shared,&shared_length,limits);
            uint8_t kek[32];
            memset(kek,0,sizeof(kek));
            if(status==HPKCS7_OK)
            {
                if((shared_length==0U) || (wrap_info.key_length>sizeof(kek))
                        || (hx963kdf(kdf_hash,shared,shared_length,NULL,0,kek,wrap_info.key_length)!=0))
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
            }
            uint8_t *wrapped=NULL;
            size_t wrapped_length=0;
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_wrap_cek(&wrap_info,kek,wrap_info.key_length,cek,cek_length,&wrapped,&wrapped_length,limits);
            }
            if(status==HPKCS7_OK)
            {
                size_t total=0;
                if(!hpkcs7_size_add(kem_ciphertext_length,wrapped_length,&total) || (total>limits->max_encrypted_key_length))
                {
                    status=HPKCS7_ERROR_TOO_LARGE;
                }
                if(status==HPKCS7_OK)
                {
                    encrypted_key=(uint8_t *)hmalloc(total);
                    if(encrypted_key==NULL)
                    {
                        status=HPKCS7_ERROR_ALLOCATION;
                    }
                    else
                    {
                        memcpy(encrypted_key,kem_ciphertext,kem_ciphertext_length);
                        memcpy(encrypted_key+kem_ciphertext_length,wrapped,wrapped_length);
                        encrypted_key_length=total;
                    }
                }
            }
            if(wrapped!=NULL)
            {
                hsecure_zero(wrapped,wrapped_length);
                hfree(wrapped);
            }
            hsecure_zero(kek,sizeof(kek));
            hsecure_zero(shared,sizeof(shared));
            if(kem_ciphertext!=NULL)
            {
                hsecure_zero(kem_ciphertext,kem_ciphertext_length);
                hfree(kem_ciphertext);
            }
        }
    }
    else
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(status!=HPKCS7_OK)
    {
        if(encrypted_key!=NULL)
        {
            hsecure_zero(encrypted_key,encrypted_key_length);
            hfree(encrypted_key);
        }
        hpkcs7_recipient_info_free(info);
        return status;
    }
    kt->encrypted_key=encrypted_key;
    kt->encrypted_key_length=encrypted_key_length;
    hsecure_zero(&spki,sizeof(spki));
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_recipient_encrypt_kek(const hpkcs7_recipient_encrypt_params_t *rp,const uint8_t *cek,size_t cek_length,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info)
{
    if((rp->kek==NULL) || (rp->kek_length==0U) || (rp->key_identifier==NULL) || (rp->key_identifier_length==0U))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(rp->key_identifier_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    info->type=HPKCS7_RECIPIENT_INFO_KEK;
    hpkcs7_kek_recipient_info_t *kek=&info->content.kek;
    hpkcs7_key_wrap_algorithm_t wrap_algorithm=rp->key_wrap_algorithm;
    if(wrap_algorithm==HPKCS7_KEY_WRAP_AUTO)
    {
        if(rp->kek_length==16U) wrap_algorithm=HPKCS7_KEY_WRAP_AES128;
        else if(rp->kek_length==24U) wrap_algorithm=HPKCS7_KEY_WRAP_AES192;
        else if(rp->kek_length==32U) wrap_algorithm=HPKCS7_KEY_WRAP_AES256;
        else wrap_algorithm=HPKCS7_KEY_WRAP_AES128;
    }
    hpkcs7_key_wrap_info_t wrap_info;
    hpkcs7_status_t status=hpkcs7_internal_build_key_wrap_algorithm(wrap_algorithm,limits,&kek->key_encryption_algorithm);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&kek->key_encryption_algorithm,limits,&wrap_info);
    }
    if((status==HPKCS7_OK) && (wrap_info.key_length!=rp->kek_length))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        kek->version=4U;
        kek->kekid.key_identifier=(uint8_t *)hmalloc(rp->key_identifier_length);
        if(kek->kekid.key_identifier==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            memcpy(kek->kekid.key_identifier,rp->key_identifier,rp->key_identifier_length);
            kek->kekid.key_identifier_length=rp->key_identifier_length;
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_wrap_cek(&wrap_info,rp->kek,rp->kek_length,cek,cek_length,&kek->encrypted_key,&kek->encrypted_key_length,limits);
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_pwri_wrap_key(const uint8_t *kek,size_t kek_length,const uint8_t *iv,const uint8_t *cek,size_t cek_length,uint8_t **output,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((kek==NULL) || (iv==NULL) || (cek==NULL) || (cek_length==0U) || (cek_length>255U)
            || (output==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *output=NULL;
    *output_length=0;
    size_t total=((cek_length+4U+15U)/16U)*16U;
    if(total<32U)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if((total>limits->max_encrypted_key_length) || (total>limits->max_content_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *buffer=(uint8_t *)hmalloc(total);
    if(buffer==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(buffer,0,total);
    buffer[0]=(uint8_t)cek_length;
    buffer[1]=(uint8_t)(cek[0]^0xFFU);
    buffer[2]=(uint8_t)((cek_length>1U?cek[1]:0U)^0xFFU);
    buffer[3]=(uint8_t)((cek_length>2U?cek[2]:0U)^0xFFU);
    memcpy(buffer+4U,cek,cek_length);
    if(total>cek_length+4U)
    {
        if(!hpkcs7_random_bytes(buffer+4U+cek_length,total-4U-cek_length))
        {
            hsecure_zero(buffer,total);
            hfree(buffer);
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
    }
    haes_key_t key;
    memset(&key,0,sizeof(key));
    uint8_t state[16];
    memcpy(state,iv,16U);
    if(haes_set_encrypt_key(kek,(int)(kek_length*8U),&key)!=0)
    {
        hsecure_zero(&key,sizeof(key));
        hsecure_zero(state,sizeof(state));
        hsecure_zero(buffer,total);
        hfree(buffer);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    haes_cbc_encrypt(buffer,buffer,total,&key,state,true);
    haes_cbc_encrypt(buffer,buffer,total,&key,state,true);
    hsecure_zero(&key,sizeof(key));
    hsecure_zero(state,sizeof(state));
    *output=buffer;
    *output_length=total;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_pwri_unwrap_key(const uint8_t *kek,size_t kek_length,const uint8_t *iv,const uint8_t *encrypted,size_t encrypted_length,uint8_t *cek,size_t cek_capacity,size_t *cek_length)
{
    if((kek==NULL) || (iv==NULL) || (encrypted==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    if((encrypted_length<32U) || ((encrypted_length%16U)!=0))
    {
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t *temp=(uint8_t *)hmalloc(encrypted_length);
    if(temp==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(temp,0,encrypted_length);
    haes_key_t key;
    memset(&key,0,sizeof(key));
    bool ok=false;
    if(haes_set_decrypt_key(kek,(int)(kek_length*8U),&key)==0)
    {
        uint8_t iv2[16];
        uint8_t last_plain[16];
        haes_decrypt(encrypted+encrypted_length-16U,last_plain,&key);
        for(size_t i=0; i<16U; i++)
        {
            iv2[i]=(uint8_t)(last_plain[i]^encrypted[encrypted_length-32U+i]);
        }
        uint8_t state[16];
        memcpy(state,iv2,sizeof(state));
        haes_cbc_encrypt(encrypted,temp,encrypted_length,&key,state,false);
        memcpy(state,iv,16U);
        haes_cbc_encrypt(temp,temp,encrypted_length,&key,state,false);
        uint8_t check=(uint8_t)(((temp[1]^temp[4])&(temp[2]^temp[5])&(temp[3]^temp[6])));
        size_t length=(size_t)temp[0];
        if((check==0xFFU) && (length>0U) && (length<=cek_capacity) && (encrypted_length>=4U+length))
        {
            memcpy(cek,temp+4U,length);
            *cek_length=length;
            ok=true;
        }
        hsecure_zero(iv2,sizeof(iv2));
        hsecure_zero(last_plain,sizeof(last_plain));
        hsecure_zero(state,sizeof(state));
    }
    hsecure_zero(&key,sizeof(key));
    hsecure_zero(temp,encrypted_length);
    hfree(temp);
    if(!ok)
    {
        hsecure_zero(cek,cek_capacity);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    return HPKCS7_OK;
}

static bool hpkcs7_pbkdf2_hash_from_x509(hx509_digest_algorithm_t digest,hpbkdf2_hash_t *hash)
{
    if(hash==NULL)
    {
        return false;
    }
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA1: *hash=HPBKDF2_HASH_SHA1; return true;
    case HX509_DIGEST_ALGORITHM_SHA224: *hash=HPBKDF2_HASH_SHA224; return true;
    case HX509_DIGEST_ALGORITHM_SHA256: *hash=HPBKDF2_HASH_SHA256; return true;
    case HX509_DIGEST_ALGORITHM_SHA384: *hash=HPBKDF2_HASH_SHA384; return true;
    case HX509_DIGEST_ALGORITHM_SHA512: *hash=HPBKDF2_HASH_SHA512; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_224: *hash=HPBKDF2_HASH_SHA3_224; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_256: *hash=HPBKDF2_HASH_SHA3_256; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_384: *hash=HPBKDF2_HASH_SHA3_384; return true;
    case HX509_DIGEST_ALGORITHM_SHA3_512: *hash=HPBKDF2_HASH_SHA3_512; return true;
    default: return false;
    }
}

static hx509_digest_algorithm_t hpkcs7_digest_from_pbkdf2_hash(hpbkdf2_hash_t hash)
{
    switch(hash)
    {
    case HPBKDF2_HASH_SHA1: return HX509_DIGEST_ALGORITHM_SHA1;
    case HPBKDF2_HASH_SHA224: return HX509_DIGEST_ALGORITHM_SHA224;
    case HPBKDF2_HASH_SHA256: return HX509_DIGEST_ALGORITHM_SHA256;
    case HPBKDF2_HASH_SHA384: return HX509_DIGEST_ALGORITHM_SHA384;
    case HPBKDF2_HASH_SHA512: return HX509_DIGEST_ALGORITHM_SHA512;
    case HPBKDF2_HASH_SHA3_224: return HX509_DIGEST_ALGORITHM_SHA3_224;
    case HPBKDF2_HASH_SHA3_256: return HX509_DIGEST_ALGORITHM_SHA3_256;
    case HPBKDF2_HASH_SHA3_384: return HX509_DIGEST_ALGORITHM_SHA3_384;
    case HPBKDF2_HASH_SHA3_512: return HX509_DIGEST_ALGORITHM_SHA3_512;
    default: return HX509_DIGEST_ALGORITHM_NONE;
    }
}

static hpkcs7_status_t hpkcs7_recipient_encrypt_password(const hpkcs7_recipient_encrypt_params_t *rp,const uint8_t *cek,size_t cek_length,bool allow_weak,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info)
{
    if((rp->password==NULL) || (rp->password_length==0U))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(rp->password_length>limits->max_password_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    info->type=HPKCS7_RECIPIENT_INFO_PASSWORD;
    hpkcs7_password_recipient_info_t *pw=&info->content.password;
    hpkcs7_content_cipher_t key_cipher=rp->key_encryption_cipher;
    if(key_cipher==HPKCS7_CONTENT_CIPHER_DEFAULT)
    {
        if(cek_length==16U) key_cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        else if(cek_length==24U) key_cipher=HPKCS7_CONTENT_CIPHER_AES192_CBC;
        else key_cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
    }
    if((key_cipher!=HPKCS7_CONTENT_CIPHER_AES128_CBC) && (key_cipher!=HPKCS7_CONTENT_CIPHER_AES192_CBC)
            && (key_cipher!=HPKCS7_CONTENT_CIPHER_AES256_CBC))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    hx509_digest_algorithm_t digest=(rp->hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?HX509_DIGEST_ALGORITHM_SHA256:rp->hash_algorithm;
    hpkcs7_status_t status=hpkcs7_digest_weak_check(digest,allow_weak);
    hpbkdf2_hash_t prf=HPBKDF2_HASH_SHA256;
    if((status==HPKCS7_OK) && !hpkcs7_pbkdf2_hash_from_x509(digest,&prf))
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    uint32_t iterations=(rp->kdf_iterations!=0U)?rp->kdf_iterations:10000U;
    if((status==HPKCS7_OK) && ((size_t)iterations>limits->max_kdf_iterations))
    {
        status=HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *salt=NULL;
    size_t salt_length=0;
    bool generated_salt=false;
    if(status==HPKCS7_OK)
    {
        if((rp->salt!=NULL) || (rp->salt_length!=0U))
        {
            if((rp->salt==NULL) || (rp->salt_length==0U) || (rp->salt_length>limits->max_salt_length))
            {
                status=(rp->salt_length>limits->max_salt_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            else
            {
                salt_length=rp->salt_length;
            }
        }
        else
        {
            salt_length=16U;
            generated_salt=true;
        }
    }
    uint8_t *salt_buffer=NULL;
    if(status==HPKCS7_OK)
    {
        salt_buffer=(uint8_t *)hmalloc(salt_length);
        if(salt_buffer==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else if(generated_salt)
        {
            if(!hpkcs7_random_bytes(salt_buffer,salt_length))
            {
                status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
            }
        }
        else
        {
            memcpy(salt_buffer,rp->salt,salt_length);
        }
    }
    salt=salt_buffer;
    size_t key_length=hpkcs7_internal_content_cipher_key_length(key_cipher);
    uint8_t inner_iv[16];
    memset(inner_iv,0,sizeof(inner_iv));
    hpkcs7_algorithm_identifier_t inner_alg;
    hpkcs7_algorithm_identifier_init(&inner_alg);
    if(status==HPKCS7_OK)
    {
        if(!hpkcs7_random_bytes(inner_iv,sizeof(inner_iv)))
        {
            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_build_content_cipher_algorithm(key_cipher,inner_iv,sizeof(inner_iv),0U,limits,&inner_alg);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_build_pwri_kek_algorithm(&inner_alg,limits,&pw->key_encryption_algorithm);
    }
    hpkcs7_algorithm_identifier_free(&inner_alg);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_build_pbkdf2_algorithm(prf,salt,salt_length,iterations,(uint32_t)key_length,true,limits,&pw->key_derivation_algorithm);
        if(status==HPKCS7_OK)
        {
            pw->has_key_derivation_algorithm=true;
        }
    }
    if(status==HPKCS7_OK)
    {
        uint8_t kek[32];
        memset(kek,0,sizeof(kek));
        if(hpbkdf2(prf,rp->password,rp->password_length,salt,salt_length,iterations,kek,key_length)!=0)
        {
            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_pwri_wrap_key(kek,key_length,inner_iv,cek,cek_length,&pw->encrypted_key,&pw->encrypted_key_length,limits);
        }
        hsecure_zero(kek,sizeof(kek));
    }
    if(salt_buffer!=NULL)
    {
        hsecure_zero(salt_buffer,salt_length);
        hfree(salt_buffer);
    }
    hsecure_zero(inner_iv,sizeof(inner_iv));
    pw->version=0U;
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_originator_identifier_from_certificate(const uint8_t *certificate,size_t certificate_length,const hpkcs7_limits_t *limits,hpkcs7_originator_identifier_t *originator)
{
    if((certificate==NULL) || (certificate_length==0U) || (originator==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_certificate_info_t info;
    hpkcs7_status_t status=hpkcs7_internal_parse_certificate(certificate,certificate_length,limits,&info);
    if(status!=HPKCS7_OK)
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    hpkcs7_originator_identifier_init(originator);
    if((info.issuer==NULL) || (info.issuer_length==0U) || (info.serial_number==NULL) || (info.serial_number_length==0U))
    {
        return HPKCS7_ERROR_INVALID_CERTIFICATE;
    }
    status=hpkcs7_alloc_copy(info.issuer,info.issuer_length,&originator->issuer);
    if(status==HPKCS7_OK)
    {
        originator->issuer_length=info.issuer_length;
        status=hpkcs7_alloc_copy(info.serial_number,info.serial_number_length,&originator->serial_number);
        if(status==HPKCS7_OK)
        {
            originator->serial_number_length=info.serial_number_length;
            originator->type=HPKCS7_ORIGINATOR_IDENTIFIER_ISSUER_AND_SERIAL;
        }
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_originator_identifier_free(originator);
    }
    return status;
}

static uint16_t hpkcs7_hpke_kem_id_from_type(hpkcs7_spki_type_t type,hx509_ec_curve_t curve)
{
    if(type==HPKCS7_SPKI_X25519) return HHPKE_KEM_X25519;
    if(type==HPKCS7_SPKI_X448) return HHPKE_KEM_X448;
    if(type==HPKCS7_SPKI_EC)
    {
        if(curve==HX509_EC_CURVE_P256) return HHPKE_KEM_P256;
        if(curve==HX509_EC_CURVE_P384) return HHPKE_KEM_P384;
        if(curve==HX509_EC_CURVE_P521) return HHPKE_KEM_P521;
    }
    return 0;
}

static hpkcs7_status_t hpkcs7_spki_get_hpke_public(const hpkcs7_spki_info_t *spki,uint8_t *buffer,size_t capacity,const uint8_t **public_key,size_t *public_key_length,uint16_t *kem_id,hx509_ec_curve_t *curve_out)
{
    if((spki==NULL) || (buffer==NULL) || (public_key==NULL) || (public_key_length==NULL) || (kem_id==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(curve_out!=NULL) *curve_out=spki->ec_curve;
    if((spki->type==HPKCS7_SPKI_X25519) || (spki->type==HPKCS7_SPKI_X448))
    {
        *kem_id=hpkcs7_hpke_kem_id_from_type(spki->type,spki->ec_curve);
        *public_key=spki->key_bytes;
        *public_key_length=spki->key_length;
        return HPKCS7_OK;
    }
    if(spki->type==HPKCS7_SPKI_EC)
    {
        uint16_t id=hpkcs7_hpke_kem_id_from_type(spki->type,spki->ec_curve);
        if(id==0U)
        {
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        uint8_t compressed[160];
        size_t compressed_length=sizeof(compressed);
        if(!hpkcs7_ec_normalize_peer(spki->ec_curve,spki->key_bytes,spki->key_length,compressed,&compressed_length))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        size_t uncompressed_length=capacity;
        if(!hpkcs7_ec_uncompressed_from_compressed(spki->ec_curve,compressed,compressed_length,buffer,&uncompressed_length))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        *public_key=buffer;
        *public_key_length=uncompressed_length;
        *kem_id=id;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
}

static hpkcs7_status_t hpkcs7_build_kem_originator_spki(const hpkcs7_spki_info_t *spki,const uint8_t *enc,size_t enc_length,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits)
{
    if((spki==NULL) || (enc==NULL) || (enc_length==0U) || (output==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(spki->type==HPKCS7_SPKI_X25519)
    {
        return hpkcs7_spki_build_simple(hpkcs7_enc_oid_x25519,sizeof(hpkcs7_enc_oid_x25519),enc,enc_length,output,limits);
    }
    if(spki->type==HPKCS7_SPKI_X448)
    {
        return hpkcs7_spki_build_simple(hpkcs7_enc_oid_x448,sizeof(hpkcs7_enc_oid_x448),enc,enc_length,output,limits);
    }
    if((spki->type==HPKCS7_SPKI_EC) && (hpkcs7_hpke_kem_id_from_type(spki->type,spki->ec_curve)!=0U))
    {
        return hpkcs7_spki_build_ec(enc,enc_length,spki->ec_curve,false,output,limits);
    }
    return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
}

static bool hpkcs7_hpke_kdf_from_digest(hx509_digest_algorithm_t digest,uint16_t *kdf_id)
{
    if(kdf_id==NULL)
    {
        return false;
    }
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA256: *kdf_id=HHPKE_KDF_SHA256; return true;
    case HX509_DIGEST_ALGORITHM_SHA384: *kdf_id=HHPKE_KDF_SHA384; return true;
    case HX509_DIGEST_ALGORITHM_SHA512: *kdf_id=HHPKE_KDF_SHA512; return true;
    default: return false;
    }
}

static const uint8_t hpkcs7_hpke_export_context[]="hpkcs7-kek";

static hpkcs7_status_t hpkcs7_recipient_encrypt_key_agree(const hpkcs7_recipient_encrypt_params_t *rp,const uint8_t *cek,size_t cek_length,bool allow_weak,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info)
{
    const uint8_t *spki_data=NULL;
    size_t spki_length=0;
    info->type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
    hpkcs7_key_agree_recipient_info_t *ka=&info->content.key_agree;
    hpkcs7_recipient_identifier_t rid;
    hpkcs7_recipient_identifier_init(&rid);
    hpkcs7_status_t status=hpkcs7_recipient_encrypt_prepare(rp,limits,&spki_data,&spki_length,&rid);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    hpkcs7_spki_info_t spki;
    status=hpkcs7_parse_spki(spki_data,spki_length,limits,&spki);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_identifier_free(&rid);
        hpkcs7_recipient_info_free(info);
        return status;
    }
    hpkcs7_key_agreement_algorithm_t agreement=HPKCS7_KEY_AGREEMENT_AUTO;
    switch(spki.type)
    {
    case HPKCS7_SPKI_EC: agreement=HPKCS7_KEY_AGREEMENT_ECDH; break;
    case HPKCS7_SPKI_X25519: agreement=HPKCS7_KEY_AGREEMENT_X25519; break;
    case HPKCS7_SPKI_X448: agreement=HPKCS7_KEY_AGREEMENT_X448; break;
    case HPKCS7_SPKI_SM2: agreement=HPKCS7_KEY_AGREEMENT_SM2; break;
    case HPKCS7_SPKI_DH: agreement=HPKCS7_KEY_AGREEMENT_DH; break;
    case HPKCS7_SPKI_GOST: agreement=HPKCS7_KEY_AGREEMENT_GOST; break;
    default:
        hpkcs7_recipient_identifier_free(&rid);
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if((rp->agreement_algorithm==HPKCS7_KEY_AGREEMENT_HPKE) || (rp->agreement_algorithm==HPKCS7_KEY_AGREEMENT_KEM))
    {
        uint8_t temporary_key[160];
        const uint8_t *temporary_public=NULL;
        size_t temporary_public_length=0;
        uint16_t temporary_kem=0;
        if(hpkcs7_spki_get_hpke_public(&spki,temporary_key,sizeof(temporary_key),&temporary_public,&temporary_public_length,&temporary_kem,NULL)!=HPKCS7_OK)
        {
            hpkcs7_recipient_identifier_free(&rid);
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        agreement=rp->agreement_algorithm;
    }
    else if((rp->agreement_algorithm!=HPKCS7_KEY_AGREEMENT_AUTO) && (rp->agreement_algorithm!=agreement))
    {
        hpkcs7_recipient_identifier_free(&rid);
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_key_wrap_algorithm_t wrap_algorithm=rp->key_wrap_algorithm;
    if(wrap_algorithm==HPKCS7_KEY_WRAP_AUTO)
    {
        if(cek_length==16U) wrap_algorithm=HPKCS7_KEY_WRAP_AES128;
        else if(cek_length==24U) wrap_algorithm=HPKCS7_KEY_WRAP_AES192;
        else if(cek_length==32U) wrap_algorithm=HPKCS7_KEY_WRAP_AES256;
        else
        {
            hpkcs7_recipient_identifier_free(&rid);
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    hpkcs7_key_agreement_scheme_t scheme;
    memset(&scheme,0,sizeof(scheme));
    hpkcs7_algorithm_identifier_t wrap_alg;
    hpkcs7_algorithm_identifier_init(&wrap_alg);
    status=hpkcs7_internal_build_key_wrap_algorithm(wrap_algorithm,limits,&wrap_alg);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&wrap_alg,limits,&scheme.wrap);
    }
    hpkcs7_algorithm_identifier_free(&wrap_alg);
    if(status==HPKCS7_OK)
    {
        if(agreement==HPKCS7_KEY_AGREEMENT_DH)
        {
            scheme.is_dh=true;
            scheme.hash=HX509_DIGEST_ALGORITHM_SHA1;
            if((scheme.wrap.algorithm==HPKCS7_KEY_WRAP_AES128_PAD) || (scheme.wrap.algorithm==HPKCS7_KEY_WRAP_AES192_PAD)
                    || (scheme.wrap.algorithm==HPKCS7_KEY_WRAP_AES256_PAD))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        else if(agreement==HPKCS7_KEY_AGREEMENT_GOST)
        {
            hgost_curve_id_t curve_id=spki.gost_curve;
            const hgost_curve_t *gost_curve=hgost_curve_get(curve_id);
            if(gost_curve==NULL)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            else
            {
                scheme.is_gost=true;
                scheme.gost_512=(gost_curve->bytes==64U);
            }
        }
        else if((agreement==HPKCS7_KEY_AGREEMENT_HPKE) || (agreement==HPKCS7_KEY_AGREEMENT_KEM))
        {
            uint8_t temporary_key[160];
            const uint8_t *temporary_public=NULL;
            size_t temporary_public_length=0;
            uint16_t kem_id=0;
            status=hpkcs7_spki_get_hpke_public(&spki,temporary_key,sizeof(temporary_key),&temporary_public,&temporary_public_length,&kem_id,NULL);
            if(status==HPKCS7_OK)
            {
                if(agreement==HPKCS7_KEY_AGREEMENT_HPKE)
                {
                    hx509_digest_algorithm_t digest=(rp->hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?HX509_DIGEST_ALGORITHM_SHA256:rp->hash_algorithm;
                    uint16_t kdf_id=0;
                    if(!hpkcs7_hpke_kdf_from_digest(digest,&kdf_id))
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                    else
                    {
                        scheme.is_hpke=true;
                        scheme.hpke_kem_id=kem_id;
                        scheme.hpke_kdf_id=kdf_id;
                        scheme.hpke_aead_id=HHPKE_AEAD_AES128_GCM;
                        scheme.hash=digest;
                    }
                }
                else
                {
                    scheme.is_kem=true;
                    scheme.hpke_kem_id=kem_id;
                    scheme.hash=(rp->hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?HX509_DIGEST_ALGORITHM_SHA256:rp->hash_algorithm;
                    if((scheme.hash!=HX509_DIGEST_ALGORITHM_SHA1) && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA224)
                            && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA256) && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA384)
                            && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA512))
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_digest_weak_check(scheme.hash,allow_weak);
                    }
                }
            }
        }
        else
        {
            scheme.is_ecdh=true;
            scheme.is_hkdf=rp->use_hkdf;
            scheme.hash=(rp->hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?HX509_DIGEST_ALGORITHM_SHA256:rp->hash_algorithm;
            if(scheme.is_hkdf)
            {
                if((scheme.hash!=HX509_DIGEST_ALGORITHM_SHA256) && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA384)
                        && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA512))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
            }
            else if((scheme.hash!=HX509_DIGEST_ALGORITHM_SHA1) && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA224)
                    && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA256) && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA384)
                    && (scheme.hash!=HX509_DIGEST_ALGORITHM_SHA512))
            {
                status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_digest_weak_check(scheme.hash,allow_weak);
            }
        }
    }
    if((status==HPKCS7_OK) && scheme.is_dh)
    {
        status=hpkcs7_digest_weak_check(scheme.hash,allow_weak);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_build_key_agreement_algorithm(&scheme,limits,&ka->key_encryption_algorithm);
    }
    hpkcs7_buffer_t originator_spki;
    hpkcs7_buffer_init(&originator_spki);
    uint8_t shared[HDH_MAX_KEY_BYTES];
    memset(shared,0,sizeof(shared));
    size_t shared_length=0;
    uint8_t no_ukm[8];
    const uint8_t *ukm=NULL;
    size_t ukm_length=0;
    if(status==HPKCS7_OK)
    {
        if(rp->user_keying_material!=NULL)
        {
            if(rp->user_keying_material_length==0U || rp->user_keying_material_length>limits->max_content_length)
            {
                status=(rp->user_keying_material_length>limits->max_content_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            else
            {
                ukm=rp->user_keying_material;
                ukm_length=rp->user_keying_material_length;
            }
        }
        else if(rp->user_keying_material_length!=0U)
        {
            status=HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if((status==HPKCS7_OK) && scheme.is_gost && (ukm==NULL))
        {
            if(!hpkcs7_random_bytes(no_ukm,sizeof(no_ukm)))
            {
                status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
            }
            else
            {
                ukm=no_ukm;
                ukm_length=sizeof(no_ukm);
            }
        }
    }
    if(status==HPKCS7_OK)
    {
        if((agreement==HPKCS7_KEY_AGREEMENT_HPKE) || (agreement==HPKCS7_KEY_AGREEMENT_KEM))
        {
            uint8_t recipient_key[160];
            const uint8_t *recipient_public=NULL;
            size_t recipient_public_length=0;
            uint16_t kem_id=0;
            hx509_ec_curve_t curve=spki.ec_curve;
            status=hpkcs7_spki_get_hpke_public(&spki,recipient_key,sizeof(recipient_key),&recipient_public,&recipient_public_length,&kem_id,&curve);
            if((status==HPKCS7_OK) && (kem_id!=scheme.hpke_kem_id))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            uint8_t enc_buffer[200];
            size_t enc_length=0;
            memset(enc_buffer,0,sizeof(enc_buffer));
            if(status==HPKCS7_OK)
            {
                if(agreement==HPKCS7_KEY_AGREEMENT_HPKE)
                {
                    size_t expected_enc=hhpke_kem_enc_length(scheme.hpke_kem_id);
                    if((expected_enc==0U) || (expected_enc>sizeof(enc_buffer)))
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                    hhpke_context_ex_t hpke_ctx;
                    memset(&hpke_ctx,0,sizeof(hpke_ctx));
                    if(status==HPKCS7_OK)
                    {
                        if(!hhpke_setup_sender_kem_ex(&hpke_ctx,enc_buffer,expected_enc,recipient_public,recipient_public_length,
                                scheme.hpke_kem_id,HHPKE_MODE_BASE,scheme.hpke_kdf_id,scheme.hpke_aead_id,
                                NULL,0U,NULL,0U,ukm,ukm_length,NULL,0U))
                        {
                            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                        }
                        else
                        {
                            enc_length=expected_enc;
                            if((scheme.wrap.key_length>sizeof(shared))
                                    || !hhpke_export_ex(&hpke_ctx,hpkcs7_hpke_export_context,sizeof(hpkcs7_hpke_export_context)-1U,shared,scheme.wrap.key_length))
                            {
                                status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                            }
                            else
                            {
                                shared_length=scheme.wrap.key_length;
                            }
                        }
                        hhpke_cleanup_ex(&hpke_ctx);
                    }
                }
                else
                {
                    if(spki.type==HPKCS7_SPKI_EC)
                    {
                        hecdh_kem_curve_t ec_curve=HECDH_KEM_SECP256R1;
                        bool curve_ok=true;
                        if(curve==HX509_EC_CURVE_P256) ec_curve=HECDH_KEM_SECP256R1;
                        else if(curve==HX509_EC_CURVE_P384) ec_curve=HECDH_KEM_SECP384R1;
                        else if(curve==HX509_EC_CURVE_P521) ec_curve=HECDH_KEM_SECP521R1;
                        else curve_ok=false;
                        if(!curve_ok)
                        {
                            status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                        }
                        else
                        {
                            enc_length=sizeof(enc_buffer);
                            shared_length=sizeof(shared);
                            if(!hecdh_kem_encapsulate(ec_curve,recipient_public,recipient_public_length,enc_buffer,&enc_length,shared,&shared_length))
                            {
                                status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                            }
                        }
                    }
                    else if(spki.type==HPKCS7_SPKI_X25519)
                    {
                        if(!hx25519_kem_encapsulate(recipient_public,enc_buffer,shared))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else
                        {
                            enc_length=HX25519_BYTES;
                            shared_length=HX25519_BYTES;
                        }
                    }
                    else if(spki.type==HPKCS7_SPKI_X448)
                    {
                        if(!hx448_kem_encapsulate(recipient_public,enc_buffer,shared))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else
                        {
                            enc_length=HX448_BYTES;
                            shared_length=HX448_BYTES;
                        }
                    }
                    else
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                }
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_build_kem_originator_spki(&spki,enc_buffer,enc_length,&originator_spki,limits);
            }
            hsecure_zero(enc_buffer,sizeof(enc_buffer));
            hsecure_zero(recipient_key,sizeof(recipient_key));
        }
        else if(agreement==HPKCS7_KEY_AGREEMENT_ECDH)
        {
            size_t bytes=hpkcs7_ec_curve_bytes(spki.ec_curve);
            uint8_t recipient_compressed[160];
            size_t recipient_compressed_length=sizeof(recipient_compressed);
            if((bytes==0U) || (bytes>66U)
                    || !hpkcs7_ec_normalize_peer(spki.ec_curve,spki.key_bytes,spki.key_length,recipient_compressed,&recipient_compressed_length))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            uint8_t originator_priv[66];
            memset(originator_priv,0,sizeof(originator_priv));
            size_t originator_priv_length=sizeof(originator_priv);
            uint8_t originator_pub[160];
            size_t originator_pub_length=sizeof(originator_pub);
            if(status==HPKCS7_OK)
            {
                const uint8_t *provided_priv=NULL;
                size_t provided_length=0;
                if((rp->originator_private_key!=NULL) && (rp->originator_private_key->ec_private_key!=NULL)
                        && (rp->originator_private_key->ec_private_key_length>0U))
                {
                    if((rp->originator_private_key->ec_curve!=HX509_EC_CURVE_UNKNOWN)
                            && (rp->originator_private_key->ec_curve!=spki.ec_curve))
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                    else if(rp->originator_private_key->ec_private_key_length>bytes)
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                    else
                    {
                        provided_priv=rp->originator_private_key->ec_private_key;
                        provided_length=rp->originator_private_key->ec_private_key_length;
                    }
                }
                else if((rp->originator_private_key_material!=NULL) && (rp->originator_private_key_material_length>0U))
                {
                    if(rp->originator_private_key_material_length>bytes)
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                    else
                    {
                        provided_priv=rp->originator_private_key_material;
                        provided_length=rp->originator_private_key_material_length;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    if(provided_priv!=NULL)
                    {
                        memcpy(originator_priv+bytes-provided_length,provided_priv,provided_length);
                        originator_priv_length=bytes;
                        if(!hpkcs7_ec_public_from_private(spki.ec_curve,originator_priv,originator_priv_length,originator_pub,&originator_pub_length))
                        {
                            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                        }
                    }
                    else if(!hpkcs7_ec_keygen(spki.ec_curve,originator_pub,&originator_pub_length,originator_priv,&originator_priv_length))
                    {
                        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    shared_length=bytes;
                    if(!hpkcs7_ec_ecdh(spki.ec_curve,recipient_compressed,recipient_compressed_length,originator_priv,originator_priv_length,shared,&shared_length))
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                }
                uint8_t uncompressed[160];
                size_t uncompressed_length=sizeof(uncompressed);
                if((status==HPKCS7_OK) && !hpkcs7_ec_uncompressed_from_compressed(spki.ec_curve,originator_pub,originator_pub_length,uncompressed,&uncompressed_length))
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_spki_build_ec(uncompressed,uncompressed_length,spki.ec_curve,false,&originator_spki,limits);
                }
            }
            hsecure_zero(originator_priv,sizeof(originator_priv));
            hsecure_zero(originator_pub,sizeof(originator_pub));
        }
        else if(agreement==HPKCS7_KEY_AGREEMENT_SM2)
        {
            hsm2_public_key_t recipient_public;
            memset(recipient_public,0,sizeof(recipient_public));
            if((spki.key_length!=sizeof(recipient_public)) || (spki.key_bytes[0]!=0x04U))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                memcpy(recipient_public,spki.key_bytes,sizeof(recipient_public));
                hsm2_private_key_t originator_private;
                hsm2_public_key_t originator_public;
                memset(originator_private,0,sizeof(originator_private));
                memset(originator_public,0,sizeof(originator_public));
                const uint8_t *provided_priv=NULL;
                if((rp->originator_private_key!=NULL) && (rp->originator_private_key->sm2_private_key!=NULL)
                        && (rp->originator_private_key->sm2_private_key_length==HSM2_PRIVATE_KEY_SIZE))
                {
                    provided_priv=rp->originator_private_key->sm2_private_key;
                }
                else if((rp->originator_private_key_material!=NULL) && (rp->originator_private_key_material_length==HSM2_PRIVATE_KEY_SIZE))
                {
                    provided_priv=rp->originator_private_key_material;
                }
                if(provided_priv!=NULL)
                {
                    memcpy(originator_private,provided_priv,HSM2_PRIVATE_KEY_SIZE);
                    if(hsm2_public_key_from_private(&hsm2_curve_sm2,originator_public,originator_private)==0)
                    {
                        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                    }
                }
                else
                {
                    if(hsm2_keygen(&hsm2_curve_sm2,originator_public,originator_private)==0)
                    {
                        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    uint8_t shared_sm2[HSM2_BYTES];
                    if(hsm2_ecdh_keygen(&hsm2_curve_sm2,recipient_public,originator_private,shared_sm2)==0)
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        memcpy(shared,shared_sm2,sizeof(shared_sm2));
                        shared_length=sizeof(shared_sm2);
                    }
                    hsecure_zero(shared_sm2,sizeof(shared_sm2));
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_spki_build_ec(originator_public,sizeof(originator_public),HX509_EC_CURVE_UNKNOWN,true,&originator_spki,limits);
                }
                hsecure_zero(originator_private,sizeof(originator_private));
                hsecure_zero(originator_public,sizeof(originator_public));
            }
            hsecure_zero(recipient_public,sizeof(recipient_public));
        }
        else if(agreement==HPKCS7_KEY_AGREEMENT_X25519)
        {
            if(spki.key_length!=HX25519_BYTES)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                uint8_t private_key[HX25519_BYTES];
                uint8_t public_key[HX25519_BYTES];
                memset(private_key,0,sizeof(private_key));
                memset(public_key,0,sizeof(public_key));
                bool provided=false;
                if((rp->originator_private_key_material!=NULL) && (rp->originator_private_key_material_length==HX25519_BYTES))
                {
                    memcpy(private_key,rp->originator_private_key_material,HX25519_BYTES);
                    provided=true;
                }
                if(provided)
                {
                    uint8_t base[HX25519_BYTES];
                    memset(base,0,sizeof(base));
                    base[0]=9U;
                    hx25519_scalarmult(public_key,private_key,base);
                    hsecure_zero(base,sizeof(base));
                }
                else if(!hx25519_kem_keygen(public_key,private_key))
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
                if((status==HPKCS7_OK) && !hx25519_kem_decapsulate(private_key,spki.key_bytes,shared))
                {
                    status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                }
                if(status==HPKCS7_OK)
                {
                    shared_length=HX25519_BYTES;
                    status=hpkcs7_spki_build_simple(hpkcs7_enc_oid_x25519,sizeof(hpkcs7_enc_oid_x25519),public_key,sizeof(public_key),&originator_spki,limits);
                }
                hsecure_zero(private_key,sizeof(private_key));
                hsecure_zero(public_key,sizeof(public_key));
            }
        }
        else if(agreement==HPKCS7_KEY_AGREEMENT_X448)
        {
            if(spki.key_length!=HX448_BYTES)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                uint8_t private_key[HX448_BYTES];
                uint8_t public_key[HX448_BYTES];
                memset(private_key,0,sizeof(private_key));
                memset(public_key,0,sizeof(public_key));
                bool provided=false;
                if((rp->originator_private_key_material!=NULL) && (rp->originator_private_key_material_length==HX448_BYTES))
                {
                    memcpy(private_key,rp->originator_private_key_material,HX448_BYTES);
                    provided=true;
                }
                if(provided)
                {
                    uint8_t base[HX448_BYTES];
                    memset(base,0,sizeof(base));
                    base[0]=5U;
                    hx448_scalarmult(public_key,private_key,base);
                    hsecure_zero(base,sizeof(base));
                }
                else if(!hx448_kem_keygen(public_key,private_key))
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
                if((status==HPKCS7_OK) && !hx448_kem_decapsulate(private_key,spki.key_bytes,shared))
                {
                    status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                }
                if(status==HPKCS7_OK)
                {
                    shared_length=HX448_BYTES;
                    status=hpkcs7_spki_build_simple(hpkcs7_enc_oid_x448,sizeof(hpkcs7_enc_oid_x448),public_key,sizeof(public_key),&originator_spki,limits);
                }
                hsecure_zero(private_key,sizeof(private_key));
                hsecure_zero(public_key,sizeof(public_key));
            }
        }
        else if(agreement==HPKCS7_KEY_AGREEMENT_DH)
        {
            hdh_group_t group=(rp->dh_group==0)?HDH_GROUP_FFDHE2048:rp->dh_group;
            hdh_params_t *params=(hdh_params_t *)hmalloc(sizeof(hdh_params_t));
            hdh_key_t *dh_key=(hdh_key_t *)hmalloc(sizeof(hdh_key_t));
            if((params==NULL) || (dh_key==NULL))
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            if((params!=NULL) && (dh_key!=NULL))
            {
                memset(params,0,sizeof(*params));
                memset(dh_key,0,sizeof(*dh_key));
                if(!hdh_get_group_params(group,params))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                bool provided=false;
                if((status==HPKCS7_OK) && (rp->originator_private_key_material!=NULL) && (rp->originator_private_key_material_length>0U))
                {
                    if(rp->originator_private_key_material_length>HDH_MAX_KEY_BYTES)
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                    else
                    {
                        memcpy(dh_key->x,rp->originator_private_key_material,rp->originator_private_key_material_length);
                        dh_key->x_length=rp->originator_private_key_material_length;
                        size_t y_length=sizeof(dh_key->y);
                        if(!hdh_compute_public_key(params,dh_key->x,dh_key->x_length,dh_key->y,&y_length))
                        {
                            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                        }
                        else
                        {
                            dh_key->y_length=y_length;
                            provided=true;
                        }
                    }
                }
                if((status==HPKCS7_OK) && !provided)
                {
                    bool generated=false;
                    for(size_t attempt=0; attempt<64U; attempt++)
                    {
                        if(!hdh_keygen(params,dh_key))
                        {
                            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                            break;
                        }
                        if((dh_key->y_length==params->p_length) && (dh_key->y_length>0U)
                                && ((dh_key->y[0]&0x80U)!=0U))
                        {
                            generated=true;
                            break;
                        }
                    }
                    if((status==HPKCS7_OK) && !generated)
                    {
                        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    shared_length=sizeof(shared);
                    if(!hdh_shared_secret_ex(params,dh_key,spki.key_bytes,spki.key_length,shared,&shared_length,true))
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_spki_build_dh(dh_key->y,dh_key->y_length,&originator_spki,limits);
                }
                hsecure_zero(params,sizeof(*params));
                hsecure_zero(dh_key,sizeof(*dh_key));
            }
            if(params!=NULL) hfree(params);
            if(dh_key!=NULL) hfree(dh_key);
        }
        else if(agreement==HPKCS7_KEY_AGREEMENT_GOST)
        {
            const hgost_curve_t *gost_curve=hgost_curve_get(spki.gost_curve);
            size_t bytes=(gost_curve!=NULL)?gost_curve->bytes:0U;
            if((gost_curve==NULL) || (bytes!=32U && bytes!=64U) || (spki.key_length!=2U*bytes))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                uint8_t private_key[HGOST_CURVE_BYTES_MAX];
                uint8_t public_key[2U*HGOST_CURVE_BYTES_MAX];
                memset(private_key,0,sizeof(private_key));
                memset(public_key,0,sizeof(public_key));
                bool provided=false;
                if((rp->originator_private_key!=NULL) && (rp->originator_private_key->gost_private_key!=NULL)
                        && (rp->originator_private_key->gost_private_key_length==bytes))
                {
                    for(size_t i=0;i<bytes;i++)
                    {
                        private_key[i]=rp->originator_private_key->gost_private_key[bytes-1U-i];
                    }
                    provided=true;
                }
                else if((rp->originator_private_key_material!=NULL) && (rp->originator_private_key_material_length==bytes))
                {
                    for(size_t i=0;i<bytes;i++)
                    {
                        private_key[i]=rp->originator_private_key_material[bytes-1U-i];
                    }
                    provided=true;
                }
                if(provided)
                {
                    if(!hgost_public_key_from_private(gost_curve,private_key,public_key))
                    {
                        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                    }
                }
                else if(!hgost_keygen(gost_curve,public_key,private_key))
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
                if((status==HPKCS7_OK) && (ukm==NULL || ukm_length==0U))
                {
                    status=HPKCS7_ERROR_MISSING;
                }
                if(status==HPKCS7_OK)
                {
                    uint8_t vko[64];
                    bool ok=false;
                    if(bytes==32U)
                    {
                        ok=hgost_vko_gost3410_2012_256(gost_curve,private_key,spki.key_bytes,ukm,ukm_length,vko);
                        shared_length=32U;
                    }
                    else
                    {
                        ok=hgost_vko_gost3410_2012_512(gost_curve,private_key,spki.key_bytes,ukm,ukm_length,vko);
                        shared_length=64U;
                    }
                    if(!ok)
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        memcpy(shared,vko,shared_length);
                    }
                    hsecure_zero(vko,sizeof(vko));
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_spki_build_gost(public_key,2U*bytes,spki.gost_curve,&originator_spki,limits);
                }
                hsecure_zero(private_key,sizeof(private_key));
                hsecure_zero(public_key,sizeof(public_key));
            }
        }
        else
        {
            status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
    }
    uint8_t kek[32];
    memset(kek,0,sizeof(kek));
    if((status==HPKCS7_OK) && (scheme.wrap.key_length>sizeof(kek)))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_derive_agreement_kek(&scheme,ukm,ukm_length,shared,shared_length,allow_weak,kek,scheme.wrap.key_length,limits);
    }
    uint8_t *wrapped_cek=NULL;
    size_t wrapped_cek_length=0;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_wrap_cek(&scheme.wrap,kek,scheme.wrap.key_length,cek,cek_length,&wrapped_cek,&wrapped_cek_length,limits);
    }
    hsecure_zero(kek,sizeof(kek));
    hsecure_zero(shared,sizeof(shared));
    if(status==HPKCS7_OK)
    {
        /* Originator标识 */
        if(rp->use_originator_certificate)
        {
            if((agreement==HPKCS7_KEY_AGREEMENT_HPKE) || (agreement==HPKCS7_KEY_AGREEMENT_KEM)
                    || (rp->originator_certificate==NULL) || (rp->originator_certificate_length==0U)
                    || !hpkcs7_originator_certificate_matches_spki(rp->originator_certificate,rp->originator_certificate_length,&originator_spki,limits))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            else
            {
                status=hpkcs7_originator_identifier_from_certificate(rp->originator_certificate,rp->originator_certificate_length,limits,&ka->originator);
            }
        }
        else
        {
            if((originator_spki.data==NULL) || (originator_spki.length==0U))
            {
                status=HPKCS7_ERROR_MALFORMED;
            }
            else
            {
                hpkcs7_originator_identifier_init(&ka->originator);
                status=hpkcs7_alloc_copy(originator_spki.data,originator_spki.length,&ka->originator.originator_key);
                if(status==HPKCS7_OK)
                {
                    ka->originator.originator_key_length=originator_spki.length;
                    ka->originator.type=HPKCS7_ORIGINATOR_IDENTIFIER_KEY;
                }
            }
        }
    }
    if(status==HPKCS7_OK)
    {
        if((ukm!=NULL) && (ukm_length>0U))
        {
            status=hpkcs7_alloc_copy(ukm,ukm_length,&ka->user_keying_material);
            if(status==HPKCS7_OK)
            {
                ka->user_keying_material_length=ukm_length;
            }
            ka->has_user_keying_material=(status==HPKCS7_OK);
        }
    }
    if(status==HPKCS7_OK)
    {
        ka->recipient_encrypted_keys=(hpkcs7_recipient_encrypted_key_t *)hmalloc(sizeof(hpkcs7_recipient_encrypted_key_t));
        if(ka->recipient_encrypted_keys==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            memset(ka->recipient_encrypted_keys,0,sizeof(hpkcs7_recipient_encrypted_key_t));
            ka->recipient_encrypted_keys[0].rid=rid;
            hpkcs7_recipient_identifier_init(&rid);
            ka->recipient_encrypted_keys[0].encrypted_key=wrapped_cek;
            ka->recipient_encrypted_keys[0].encrypted_key_length=wrapped_cek_length;
            wrapped_cek=NULL;
            ka->recipient_encrypted_key_count=1U;
        }
    }
    if(wrapped_cek!=NULL)
    {
        hsecure_zero(wrapped_cek,wrapped_cek_length);
        hfree(wrapped_cek);
    }
    hpkcs7_recipient_identifier_free(&rid);
    hpkcs7_buffer_free(&originator_spki);
    hsecure_zero(&spki,sizeof(spki));
    hsecure_zero(shared,sizeof(shared));
    hsecure_zero(no_ukm,sizeof(no_ukm));
    if(status==HPKCS7_OK)
    {
        ka->version=3U;
    }
    else
    {
        hpkcs7_recipient_info_free(info);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_recipient_encrypt_kem(const hpkcs7_recipient_encrypt_params_t *rp,const uint8_t *cek,size_t cek_length,bool allow_weak,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info)
{
    if((rp==NULL) || (cek==NULL) || (cek_length==0U) || (limits==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    info->type=HPKCS7_RECIPIENT_INFO_OTHER;
    hpkcs7_kem_recipient_info_t *kem=&info->content.other;
    hpkcs7_kem_recipient_info_init(kem);
    const uint8_t *spki_data=NULL;
    size_t spki_length=0;
    hpkcs7_recipient_identifier_t rid;
    hpkcs7_recipient_identifier_init(&rid);
    hpkcs7_status_t status=hpkcs7_recipient_encrypt_prepare(rp,limits,&spki_data,&spki_length,&rid);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    hpkcs7_spki_info_t spki;
    status=hpkcs7_parse_spki(spki_data,spki_length,limits,&spki);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_identifier_free(&rid);
        hpkcs7_recipient_info_free(info);
        return status;
    }
    hpkcs7_kem_algorithm_t kem_algorithm=HPKCS7_KEM_ALGORITHM_NONE;
    switch(spki.type)
    {
    case HPKCS7_SPKI_ML_KEM_512: kem_algorithm=HPKCS7_KEM_ALGORITHM_ML_KEM_512; break;
    case HPKCS7_SPKI_ML_KEM_768: kem_algorithm=HPKCS7_KEM_ALGORITHM_ML_KEM_768; break;
    case HPKCS7_SPKI_ML_KEM_1024: kem_algorithm=HPKCS7_KEM_ALGORITHM_ML_KEM_1024; break;
    default:
        hsecure_zero(&spki,sizeof(spki));
        hpkcs7_recipient_identifier_free(&rid);
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    hpkcs7_kem_params_t kem_params;
    if(!hpkcs7_kem_params(kem_algorithm,&kem_params)
            || (spki.key_length!=kem_params.public_key_bytes))
    {
        hsecure_zero(&spki,sizeof(spki));
        hpkcs7_recipient_identifier_free(&rid);
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    bool public_ok=false;
    if(kem_algorithm==HPKCS7_KEM_ALGORITHM_ML_KEM_512) public_ok=hmlkem512_check_encapsulation_key(spki.key_bytes);
    else if(kem_algorithm==HPKCS7_KEM_ALGORITHM_ML_KEM_768) public_ok=hmlkem768_check_encapsulation_key(spki.key_bytes);
    else public_ok=hmlkem1024_check_encapsulation_key(spki.key_bytes);
    if(!public_ok)
    {
        hsecure_zero(&spki,sizeof(spki));
        hpkcs7_recipient_identifier_free(&rid);
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hx509_digest_algorithm_t digest=(rp->hash_algorithm==HX509_DIGEST_ALGORITHM_NONE)?HX509_DIGEST_ALGORITHM_SHA256:rp->hash_algorithm;
    hhkdf_hash_t kdf_hash=HHKDF_HASH_SHA256;
    status=hpkcs7_digest_weak_check(digest,allow_weak);
    if((status==HPKCS7_OK) && !hpkcs7_hkdf_hash_from_digest(digest,&kdf_hash))
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_build_kem_algorithm(kem_algorithm,limits,&kem->kem);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_build_kem_kdf(digest,limits,&kem->kdf);
    }
    hpkcs7_key_wrap_algorithm_t wrap_algorithm=rp->key_wrap_algorithm;
    if((status==HPKCS7_OK) && (wrap_algorithm==HPKCS7_KEY_WRAP_AUTO))
    {
        if(cek_length==16U) wrap_algorithm=HPKCS7_KEY_WRAP_AES128;
        else if(cek_length==24U) wrap_algorithm=HPKCS7_KEY_WRAP_AES192;
        else if(cek_length==32U) wrap_algorithm=HPKCS7_KEY_WRAP_AES256;
        else status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_key_wrap_info_t wrap_info;
    memset(&wrap_info,0,sizeof(wrap_info));
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_build_key_wrap_algorithm(wrap_algorithm,limits,&kem->wrap);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&kem->wrap,limits,&wrap_info);
    }
    const uint8_t *ukm=NULL;
    size_t ukm_length=0;
    if(status==HPKCS7_OK)
    {
        if(rp->user_keying_material!=NULL)
        {
            if((rp->user_keying_material_length==0U) || (rp->user_keying_material_length>limits->max_content_length))
            {
                status=(rp->user_keying_material_length>limits->max_content_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            else
            {
                ukm=rp->user_keying_material;
                ukm_length=rp->user_keying_material_length;
            }
        }
        else if(rp->user_keying_material_length!=0U)
        {
            status=HPKCS7_ERROR_INVALID_ARGUMENT;
        }
    }
    uint8_t shared[HMLKEM1024_SHARED_SECRET_BYTES];
    memset(shared,0,sizeof(shared));
    if((status==HPKCS7_OK) && (kem_params.shared_secret_bytes>sizeof(shared)))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        uint8_t *kem_ciphertext=(uint8_t *)hmalloc(kem_params.ciphertext_bytes);
        if(kem_ciphertext==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            memset(kem_ciphertext,0,kem_params.ciphertext_bytes);
            bool ok=false;
            if(kem_algorithm==HPKCS7_KEM_ALGORITHM_ML_KEM_512) ok=hmlkem512_encaps(kem_ciphertext,shared,spki.key_bytes);
            else if(kem_algorithm==HPKCS7_KEM_ALGORITHM_ML_KEM_768) ok=hmlkem768_encaps(kem_ciphertext,shared,spki.key_bytes);
            else ok=hmlkem1024_encaps(kem_ciphertext,shared,spki.key_bytes);
            if(!ok)
            {
                hsecure_zero(kem_ciphertext,kem_params.ciphertext_bytes);
                hfree(kem_ciphertext);
                status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
            }
            else
            {
                kem->kem_ciphertext=kem_ciphertext;
                kem->kem_ciphertext_length=kem_params.ciphertext_bytes;
            }
        }
    }
    hpkcs7_buffer_t other_info;
    hpkcs7_buffer_init(&other_info);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_build_kem_other_info(&kem->wrap,(uint32_t)wrap_info.key_length,ukm,ukm_length,ukm_length>0U,&other_info,limits);
    }
    uint8_t kek[32];
    memset(kek,0,sizeof(kek));
    if((status==HPKCS7_OK) && (wrap_info.key_length>sizeof(kek)))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if((status==HPKCS7_OK)
            && (hhkdf(kdf_hash,NULL,0U,shared,kem_params.shared_secret_bytes,other_info.data,other_info.length,kek,wrap_info.key_length)!=0))
    {
        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t *wrapped_cek=NULL;
    size_t wrapped_cek_length=0;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_wrap_cek(&wrap_info,kek,wrap_info.key_length,cek,cek_length,&wrapped_cek,&wrapped_cek_length,limits);
    }
    if(status==HPKCS7_OK)
    {
        kem->version=0U;
        kem->rid=rid;
        hpkcs7_recipient_identifier_init(&rid);
        kem->kek_length=(uint32_t)wrap_info.key_length;
        kem->encrypted_key=wrapped_cek;
        kem->encrypted_key_length=wrapped_cek_length;
        wrapped_cek=NULL;
        if(ukm_length>0U)
        {
            status=hpkcs7_alloc_copy(ukm,ukm_length,&kem->ukm);
            if(status==HPKCS7_OK)
            {
                kem->ukm_length=ukm_length;
                kem->has_ukm=true;
            }
        }
    }
    if(wrapped_cek!=NULL)
    {
        hsecure_zero(wrapped_cek,wrapped_cek_length);
        hfree(wrapped_cek);
    }
    hsecure_zero(kek,sizeof(kek));
    hsecure_zero(shared,sizeof(shared));
    hsecure_zero(&spki,sizeof(spki));
    hpkcs7_buffer_free(&other_info);
    hpkcs7_recipient_identifier_free(&rid);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
    }
    return status;
}

/* 结构与属性克隆 */

static hpkcs7_status_t hpkcs7_clone_attributes(const hpkcs7_attributes_t *source,const hpkcs7_limits_t *limits,hpkcs7_attributes_t *destination)
{
    if(destination==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_attributes_init(destination);
    if(source==NULL)
    {
        return HPKCS7_OK;
    }
    if(source->count==0U)
    {
        return HPKCS7_OK;
    }
    if(source->items==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_internal_validate_unsigned_attributes(source,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    size_t length=0;
    status=hpkcs7_attributes_encode(source,NULL,0,&length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t *der=(uint8_t *)hmalloc(length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    size_t encoded_length=length;
    status=hpkcs7_attributes_encode(source,der,length,&encoded_length,limits);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_attributes_parse(der,encoded_length,limits,destination);
    }
    hsecure_zero(der,length);
    hfree(der);
    return status;
}

static hpkcs7_status_t hpkcs7_clone_originator_info(const hpkcs7_originator_info_t *source,const hpkcs7_limits_t *limits,hpkcs7_originator_info_t *destination)
{
    if(destination==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_originator_info_init(destination);
    if(source==NULL)
    {
        return HPKCS7_OK;
    }
    if(!source->has_certificates && ((source->certificates.count!=0U) || (source->certificates.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!source->has_crls && ((source->crls.count!=0U) || (source->crls.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!source->has_certificates && !source->has_crls)
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_status_t status=HPKCS7_OK;
    if(source->has_certificates)
    {
        if((source->certificates.count==0U) || (source->certificates.items==NULL))
        {
            return HPKCS7_ERROR_MISSING;
        }
        if(source->certificates.count>limits->max_certificates)
        {
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        size_t bytes=0;
        if(!hpkcs7_size_mul(source->certificates.count,sizeof(hpkcs7_certificate_choice_t),&bytes))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        destination->certificates.items=(hpkcs7_certificate_choice_t *)hmalloc(bytes);
        if(destination->certificates.items==NULL)
        {
            return HPKCS7_ERROR_ALLOCATION;
        }
        memset(destination->certificates.items,0,bytes);
        for(size_t i=0; i<source->certificates.count; i++)
        {
            const hpkcs7_certificate_choice_t *choice=&source->certificates.items[i];
            if((choice->der==NULL) || (choice->der_length==0U) || (choice->der_length>limits->max_content_length))
            {
                hpkcs7_originator_info_free(destination);
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            status=hpkcs7_alloc_copy(choice->der,choice->der_length,&destination->certificates.items[i].der);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_originator_info_free(destination);
                return status;
            }
            destination->certificates.items[i].type=choice->type;
            destination->certificates.items[i].der_length=choice->der_length;
            destination->certificates.count++;
        }
        destination->has_certificates=true;
    }
    if(source->has_crls)
    {
        if((source->crls.count==0U) || (source->crls.items==NULL))
        {
            hpkcs7_originator_info_free(destination);
            return HPKCS7_ERROR_MISSING;
        }
        if(source->crls.count>limits->max_crls)
        {
            hpkcs7_originator_info_free(destination);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        size_t bytes=0;
        if(!hpkcs7_size_mul(source->crls.count,sizeof(hpkcs7_revocation_choice_t),&bytes))
        {
            hpkcs7_originator_info_free(destination);
            return HPKCS7_ERROR_TOO_LARGE;
        }
        destination->crls.items=(hpkcs7_revocation_choice_t *)hmalloc(bytes);
        if(destination->crls.items==NULL)
        {
            hpkcs7_originator_info_free(destination);
            return HPKCS7_ERROR_ALLOCATION;
        }
        memset(destination->crls.items,0,bytes);
        for(size_t i=0; i<source->crls.count; i++)
        {
            const hpkcs7_revocation_choice_t *choice=&source->crls.items[i];
            if((choice->der==NULL) || (choice->der_length==0U) || (choice->der_length>limits->max_content_length))
            {
                hpkcs7_originator_info_free(destination);
                return HPKCS7_ERROR_MALFORMED;
            }
            status=hpkcs7_alloc_copy(choice->der,choice->der_length,&destination->crls.items[i].der);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_originator_info_free(destination);
                return status;
            }
            destination->crls.items[i].type=choice->type;
            destination->crls.items[i].der_length=choice->der_length;
            destination->crls.count++;
        }
        destination->has_crls=true;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_encode_output_copy(const uint8_t *der,size_t der_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((der==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(output==NULL)
    {
        if(output_capacity!=0U)
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        *output_length=der_length;
        return HPKCS7_OK;
    }
    if(output_capacity<der_length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    if(der_length>0U)
    {
        memcpy(output,der,der_length);
    }
    *output_length=der_length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_content_type_choice(const uint8_t *content_type,size_t content_type_length,const hpkcs7_limits_t *limits,hpkcs7_oid_t *oid)
{
    if(oid==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_oid_init(oid);
    size_t default_length=0;
    const uint8_t *default_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_DATA,&default_length);
    const uint8_t *selected=default_oid;
    size_t selected_length=default_length;
    if((content_type!=NULL) || (content_type_length!=0U))
    {
        if((content_type==NULL) || (content_type_length==0U))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        selected=content_type;
        selected_length=content_type_length;
    }
    hpkcs7_status_t status=hpkcs7_oid_validate_content(selected,selected_length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_content_type_from_oid(selected,selected_length)==HPKCS7_CONTENT_TYPE_UNKNOWN)
    {
        return HPKCS7_ERROR_UNKNOWN_OID;
    }
    return hpkcs7_oid_copy(oid,selected,selected_length,limits);
}

static hpkcs7_status_t hpkcs7_recipient_set_build(const hpkcs7_recipient_encrypt_params_t *recipients,size_t recipient_count,const uint8_t *cek,size_t cek_length,bool allow_weak,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_set_t *set)
{
    if((recipients==NULL) || (recipient_count==0U) || (set==NULL))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(recipient_count>limits->max_recipients)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t bytes=0;
    if(!hpkcs7_size_mul(recipient_count,sizeof(hpkcs7_recipient_info_t),&bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_recipient_info_set_init(set);
    set->items=(hpkcs7_recipient_info_t *)hmalloc(bytes);
    if(set->items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(set->items,0,bytes);
    hpkcs7_status_t status=HPKCS7_OK;
    for(size_t i=0; (status==HPKCS7_OK) && (i<recipient_count); i++)
    {
        const hpkcs7_recipient_encrypt_params_t *rp=&recipients[i];
        if(rp->type==HPKCS7_RECIPIENT_INFO_KEY_TRANS)
        {
            status=hpkcs7_recipient_encrypt_key_trans(rp,cek,cek_length,allow_weak,limits,&set->items[i]);
        }
        else if(rp->type==HPKCS7_RECIPIENT_INFO_KEY_AGREE)
        {
            status=hpkcs7_recipient_encrypt_key_agree(rp,cek,cek_length,allow_weak,limits,&set->items[i]);
        }
        else if(rp->type==HPKCS7_RECIPIENT_INFO_KEK)
        {
            status=hpkcs7_recipient_encrypt_kek(rp,cek,cek_length,limits,&set->items[i]);
        }
        else if(rp->type==HPKCS7_RECIPIENT_INFO_PASSWORD)
        {
            status=hpkcs7_recipient_encrypt_password(rp,cek,cek_length,allow_weak,limits,&set->items[i]);
        }
        else if(rp->type==HPKCS7_RECIPIENT_INFO_OTHER)
        {
            status=hpkcs7_recipient_encrypt_kem(rp,cek,cek_length,allow_weak,limits,&set->items[i]);
        }
        else
        {
            status=HPKCS7_ERROR_UNSUPPORTED;
        }
        if(status==HPKCS7_OK)
        {
            set->count++;
        }
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_set_free(set);
    }
    return status;
}

static uint32_t hpkcs7_encrypt_enveloped_version(const hpkcs7_enveloped_data_t *data)
{
    uint32_t required=0;
    if(data->has_originator_info)
    {
        required=2;
        if(data->originator_info.has_certificates)
        {
            for(size_t i=0; i<data->originator_info.certificates.count; i++)
            {
                hpkcs7_certificate_choice_type_t type=data->originator_info.certificates.items[i].type;
                if(type==HPKCS7_CERTIFICATE_CHOICE_OTHER) return 4;
                if(type==HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V2 && required<3) required=3;
            }
        }
        if(data->originator_info.has_crls)
        {
            for(size_t i=0; i<data->originator_info.crls.count; i++)
            {
                if(data->originator_info.crls.items[i].type==HPKCS7_REVOCATION_CHOICE_OTHER) return 4;
            }
        }
    }
    if(data->has_unprotected_attributes && required<2)
    {
        required=2;
    }
    for(size_t i=0; i<data->recipient_infos.count; i++)
    {
        const hpkcs7_recipient_info_t *ri=&data->recipient_infos.items[i];
        if((ri->type==HPKCS7_RECIPIENT_INFO_PASSWORD) || (ri->type==HPKCS7_RECIPIENT_INFO_OTHER))
        {
            if(required<3) required=3;
        }
        else if(ri->type==HPKCS7_RECIPIENT_INFO_KEY_TRANS)
        {
            if(ri->content.key_trans.version!=0 && required<2) required=2;
        }
        else if(required<2)
        {
            required=2;
        }
    }
    return required;
}

hpkcs7_status_t hpkcs7_enveloped_data_encrypt(const hpkcs7_enveloped_encrypt_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((params==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((output==NULL) && (output_capacity!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL) effective=*limits;
    else hpkcs7_limits_init(&effective);
    if((params->content==NULL) && (params->content_length!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(params->content_length>effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_cipher_t cipher=params->cipher;
    if(cipher==HPKCS7_CONTENT_CIPHER_DEFAULT)
    {
        cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
    }
    size_t key_length=hpkcs7_internal_content_cipher_key_length(cipher);
    if(key_length==0U)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    bool aead=hpkcs7_internal_content_cipher_is_aead(cipher);
    size_t default_iv=16U;
    if(cipher!=HPKCS7_CONTENT_CIPHER_AES128_CBC && cipher!=HPKCS7_CONTENT_CIPHER_AES192_CBC
            && cipher!=HPKCS7_CONTENT_CIPHER_AES256_CBC)
    {
        default_iv=12U;
    }
    uint8_t iv_buffer[16];
    memset(iv_buffer,0,sizeof(iv_buffer));
    const uint8_t *iv=NULL;
    size_t iv_length=default_iv;
    if((params->iv!=NULL) || (params->iv_length!=0U))
    {
        if((params->iv==NULL) || (params->iv_length!=default_iv) || (params->iv_length>effective.max_iv_length))
        {
            return (params->iv_length>effective.max_iv_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        iv=params->iv;
        iv_length=params->iv_length;
    }
    else
    {
        if((default_iv>sizeof(iv_buffer)) || !hpkcs7_random_bytes(iv_buffer,default_iv))
        {
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        iv=iv_buffer;
        iv_length=default_iv;
    }
    uint8_t tag_length=params->tag_length;
    if(!aead)
    {
        if(tag_length!=0U)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if(cipher==HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305)
    {
        if(tag_length==0U) tag_length=16U;
        if(tag_length!=16U)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if(cipher==HPKCS7_CONTENT_CIPHER_AES128_GCM || cipher==HPKCS7_CONTENT_CIPHER_AES192_GCM
            || cipher==HPKCS7_CONTENT_CIPHER_AES256_GCM)
    {
        if(tag_length==0U) tag_length=16U;
        if((tag_length<12U) || (tag_length>16U))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else
    {
        if(tag_length==0U) tag_length=12U;
        if((tag_length<4U) || (tag_length>16U) || ((tag_length%2U)!=0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    hpkcs7_algorithm_identifier_t algorithm;
    hpkcs7_algorithm_identifier_init(&algorithm);
    hpkcs7_status_t status=hpkcs7_internal_build_content_cipher_algorithm(cipher,iv,iv_length,tag_length,&effective,&algorithm);
    hpkcs7_content_cipher_params_t cipher_params;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_content_cipher(&algorithm,&effective,&cipher_params);
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_algorithm_identifier_free(&algorithm);
        return status;
    }
    uint8_t cek[32];
    memset(cek,0,sizeof(cek));
    if(!hpkcs7_random_bytes(cek,key_length))
    {
        hpkcs7_algorithm_identifier_free(&algorithm);
        return HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    hpkcs7_buffer_t auth_der;
    hpkcs7_buffer_init(&auth_der);
    const uint8_t *aad=NULL;
    size_t aad_length=0;
    if(params->auth_attributes!=NULL)
    {
        if(!aead)
        {
            if(params->auth_attributes->count!=0U)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        else if(params->auth_attributes->count>0U)
        {
            status=hpkcs7_internal_validate_unsigned_attributes(params->auth_attributes,&effective);
            if(status==HPKCS7_OK)
            {
                size_t der_length=0;
                status=hpkcs7_attributes_encode(params->auth_attributes,NULL,0,&der_length,&effective);
                if(status==HPKCS7_OK)
                {
                    uint8_t *der=(uint8_t *)hmalloc(der_length);
                    if(der==NULL)
                    {
                        status=HPKCS7_ERROR_ALLOCATION;
                    }
                    else
                    {
                        size_t encoded_length=der_length;
                        status=hpkcs7_attributes_encode(params->auth_attributes,der,der_length,&encoded_length,&effective);
                        if(status==HPKCS7_OK)
                        {
                            status=hpkcs7_buffer_append(&auth_der,der,encoded_length);
                        }
                        hsecure_zero(der,der_length);
                        hfree(der);
                    }
                }
            }
            if(status==HPKCS7_OK)
            {
                aad=auth_der.data;
                aad_length=auth_der.length;
            }
        }
    }
    hpkcs7_cipher_output_t encrypted;
    hpkcs7_cipher_output_init(&encrypted);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_content_encrypt_with_key(&cipher_params,cek,key_length,aad,aad_length,params->content,params->content_length,&encrypted,&effective);
    }
    hpkcs7_recipient_info_set_t recipient_set;
    hpkcs7_recipient_info_set_init(&recipient_set);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_recipient_set_build(params->recipients,params->recipient_count,cek,key_length,
                                          params->allow_weak_algorithms || (HPKCS7_ALLOW_WEAK_ALGORITHMS!=0),&effective,&recipient_set);
    }
    hsecure_zero(cek,sizeof(cek));
    hpkcs7_oid_t content_type_oid;
    hpkcs7_oid_init(&content_type_oid);
    hpkcs7_originator_info_t originator;
    hpkcs7_originator_info_init(&originator);
    bool has_originator=false;
    hpkcs7_attributes_t unprotected;
    hpkcs7_attributes_init(&unprotected);
    bool has_unprotected=false;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_content_type_choice(params->content_type,params->content_type_length,&effective,&content_type_oid);
    }
    if((status==HPKCS7_OK) && (params->originator_info!=NULL))
    {
        status=hpkcs7_clone_originator_info(params->originator_info,&effective,&originator);
        has_originator=(status==HPKCS7_OK);
    }
    if((status==HPKCS7_OK) && (params->unprotected_attributes!=NULL) && (params->unprotected_attributes->count>0U))
    {
        status=hpkcs7_clone_attributes(params->unprotected_attributes,&effective,&unprotected);
        has_unprotected=(status==HPKCS7_OK);
    }
    hpkcs7_buffer_t encoded_der;
    hpkcs7_buffer_init(&encoded_der);
    if(status==HPKCS7_OK)
    {
        if(aead)
        {
            hpkcs7_auth_enveloped_data_t data;
            hpkcs7_auth_enveloped_data_init(&data);
            data.version=0U;
            if(has_originator)
            {
                data.originator_info=originator;
                memset(&originator,0,sizeof(originator));
                data.has_originator_info=true;
            }
            data.recipient_infos=recipient_set;
            memset(&recipient_set,0,sizeof(recipient_set));
            data.encrypted_content_info.content_type=content_type_oid;
            memset(&content_type_oid,0,sizeof(content_type_oid));
            data.encrypted_content_info.content_encryption_algorithm=algorithm;
            memset(&algorithm,0,sizeof(algorithm));
            data.encrypted_content_info.has_encrypted_content=true;
            data.encrypted_content_info.encrypted_content=encrypted.data;
            data.encrypted_content_info.encrypted_content_length=encrypted.length;
            encrypted.data=NULL;
            encrypted.length=0;
            if(auth_der.length>0U)
            {
                status=hpkcs7_attributes_parse(auth_der.data,auth_der.length,&effective,&data.auth_attributes);
                if(status==HPKCS7_OK)
                {
                    data.has_auth_attributes=true;
                }
            }
            if((status==HPKCS7_OK) && (encrypted.tag_length>0U))
            {
                status=hpkcs7_alloc_copy(encrypted.tag,encrypted.tag_length,&data.mac);
                if(status==HPKCS7_OK)
                {
                    data.mac_length=encrypted.tag_length;
                }
            }
            if((status==HPKCS7_OK) && has_unprotected)
            {
                data.unprotected_attributes=unprotected;
                memset(&unprotected,0,sizeof(unprotected));
                data.has_unprotected_attributes=true;
            }
            size_t length=0;
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_auth_enveloped_data_encode(&data,NULL,0,&length,&effective);
            }
            if(status==HPKCS7_OK)
            {
                uint8_t *temp=(uint8_t *)hmalloc(length);
                if(temp==NULL)
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    size_t encoded_length=length;
                    status=hpkcs7_auth_enveloped_data_encode(&data,temp,length,&encoded_length,&effective);
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_buffer_append(&encoded_der,temp,encoded_length);
                    }
                    hsecure_zero(temp,length);
                    hfree(temp);
                }
            }
            hpkcs7_auth_enveloped_data_free(&data);
        }
        else
        {
            hpkcs7_enveloped_data_t data;
            hpkcs7_enveloped_data_init(&data);
            if(has_originator)
            {
                data.originator_info=originator;
                memset(&originator,0,sizeof(originator));
                data.has_originator_info=true;
            }
            data.recipient_infos=recipient_set;
            memset(&recipient_set,0,sizeof(recipient_set));
            data.encrypted_content_info.content_type=content_type_oid;
            memset(&content_type_oid,0,sizeof(content_type_oid));
            data.encrypted_content_info.content_encryption_algorithm=algorithm;
            memset(&algorithm,0,sizeof(algorithm));
            data.encrypted_content_info.has_encrypted_content=true;
            data.encrypted_content_info.encrypted_content=encrypted.data;
            data.encrypted_content_info.encrypted_content_length=encrypted.length;
            encrypted.data=NULL;
            encrypted.length=0;
            if(has_unprotected)
            {
                data.unprotected_attributes=unprotected;
                memset(&unprotected,0,sizeof(unprotected));
                data.has_unprotected_attributes=true;
            }
            data.version=hpkcs7_encrypt_enveloped_version(&data);
            size_t length=0;
            status=hpkcs7_enveloped_data_encode(&data,NULL,0,&length,&effective);
            if(status==HPKCS7_OK)
            {
                uint8_t *temp=(uint8_t *)hmalloc(length);
                if(temp==NULL)
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    size_t encoded_length=length;
                    status=hpkcs7_enveloped_data_encode(&data,temp,length,&encoded_length,&effective);
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_buffer_append(&encoded_der,temp,encoded_length);
                    }
                    hsecure_zero(temp,length);
                    hfree(temp);
                }
            }
            hpkcs7_enveloped_data_free(&data);
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_encode_output_copy(encoded_der.data,encoded_der.length,output,output_capacity,output_length);
    }
    hpkcs7_buffer_free(&encoded_der);
    hpkcs7_buffer_free(&auth_der);
    hpkcs7_cipher_output_free(&encrypted);
    hpkcs7_algorithm_identifier_free(&algorithm);
    hpkcs7_oid_free(&content_type_oid);
    hpkcs7_recipient_info_set_free(&recipient_set);
    hpkcs7_originator_info_free(&originator);
    hpkcs7_attributes_free(&unprotected);
    hsecure_zero(cek,sizeof(cek));
    return status;
}

hpkcs7_status_t hpkcs7_encrypted_data_encrypt(const hpkcs7_encrypted_data_encrypt_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((params==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((output==NULL) && (output_capacity!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL) effective=*limits;
    else hpkcs7_limits_init(&effective);
    if((params->key==NULL) || (params->key_length==0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((params->content==NULL) && (params->content_length!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(params->content_length>effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_cipher_t cipher=params->cipher;
    if(cipher==HPKCS7_CONTENT_CIPHER_DEFAULT)
    {
        cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
    }
    if((cipher!=HPKCS7_CONTENT_CIPHER_AES128_CBC) && (cipher!=HPKCS7_CONTENT_CIPHER_AES192_CBC)
            && (cipher!=HPKCS7_CONTENT_CIPHER_AES256_CBC))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    size_t key_length=hpkcs7_internal_content_cipher_key_length(cipher);
    if(params->key_length!=key_length)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    uint8_t iv_buffer[16];
    memset(iv_buffer,0,sizeof(iv_buffer));
    const uint8_t *iv=params->iv;
    size_t iv_length=16U;
    if(params->iv!=NULL)
    {
        if(params->iv_length!=16U)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else
    {
        if(params->iv_length!=0U)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(!hpkcs7_random_bytes(iv_buffer,sizeof(iv_buffer)))
        {
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
        iv=iv_buffer;
    }
    hpkcs7_algorithm_identifier_t algorithm;
    hpkcs7_algorithm_identifier_init(&algorithm);
    hpkcs7_status_t status=hpkcs7_internal_build_content_cipher_algorithm(cipher,iv,iv_length,0U,&effective,&algorithm);
    hpkcs7_content_cipher_params_t cipher_params;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_content_cipher(&algorithm,&effective,&cipher_params);
    }
    hpkcs7_cipher_output_t encrypted;
    hpkcs7_cipher_output_init(&encrypted);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_content_encrypt_with_key(&cipher_params,params->key,params->key_length,NULL,0U,
                                              params->content,params->content_length,&encrypted,&effective);
    }
    hpkcs7_oid_t content_type_oid;
    hpkcs7_oid_init(&content_type_oid);
    hpkcs7_attributes_t unprotected;
    hpkcs7_attributes_init(&unprotected);
    bool has_unprotected=false;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_content_type_choice(params->content_type,params->content_type_length,&effective,&content_type_oid);
    }
    if((status==HPKCS7_OK) && (params->unprotected_attributes!=NULL) && (params->unprotected_attributes->count>0U))
    {
        status=hpkcs7_clone_attributes(params->unprotected_attributes,&effective,&unprotected);
        has_unprotected=(status==HPKCS7_OK);
    }
    hpkcs7_buffer_t encoded_der;
    hpkcs7_buffer_init(&encoded_der);
    if(status==HPKCS7_OK)
    {
        hpkcs7_encrypted_data_t data;
        hpkcs7_encrypted_data_init(&data);
        data.version=has_unprotected?2U:0U;
        data.encrypted_content_info.content_type=content_type_oid;
        memset(&content_type_oid,0,sizeof(content_type_oid));
        data.encrypted_content_info.content_encryption_algorithm=algorithm;
        memset(&algorithm,0,sizeof(algorithm));
        data.encrypted_content_info.has_encrypted_content=true;
        data.encrypted_content_info.encrypted_content=encrypted.data;
        data.encrypted_content_info.encrypted_content_length=encrypted.length;
        encrypted.data=NULL;
        encrypted.length=0;
        if(has_unprotected)
        {
            data.unprotected_attributes=unprotected;
            memset(&unprotected,0,sizeof(unprotected));
            data.has_unprotected_attributes=true;
        }
        size_t length=0;
        status=hpkcs7_encrypted_data_encode(&data,NULL,0,&length,&effective);
        if(status==HPKCS7_OK)
        {
            uint8_t *temp=(uint8_t *)hmalloc(length);
            if(temp==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            else
            {
                size_t encoded_length=length;
                status=hpkcs7_encrypted_data_encode(&data,temp,length,&encoded_length,&effective);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append(&encoded_der,temp,encoded_length);
                }
                hsecure_zero(temp,length);
                hfree(temp);
            }
        }
        hpkcs7_encrypted_data_free(&data);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_encode_output_copy(encoded_der.data,encoded_der.length,output,output_capacity,output_length);
    }
    hpkcs7_buffer_free(&encoded_der);
    hpkcs7_cipher_output_free(&encrypted);
    hpkcs7_algorithm_identifier_free(&algorithm);
    hpkcs7_oid_free(&content_type_oid);
    hpkcs7_attributes_free(&unprotected);
    return status;
}

/* 接收者解密 */

static hpkcs7_status_t hpkcs7_hsm_error_to_status(hhsm_error_t error,hpkcs7_status_t fallback)
{
    if(error==HHSM_OK)
    {
        return HPKCS7_OK;
    }
    if(error==HHSM_ERR_POLICY)
    {
        return HPKCS7_ERROR_POLICY_DENIED;
    }
    if(error==HHSM_ERR_NOT_SUPPORTED)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return fallback;
}

static hhsm_curve_t hpkcs7_hsm_curve_from_x509(hx509_ec_curve_t curve)
{
    switch(curve)
    {
    case HX509_EC_CURVE_P224: return HHSM_CURVE_SECP224R1;
    case HX509_EC_CURVE_P256: return HHSM_CURVE_P256;
    case HX509_EC_CURVE_P384: return HHSM_CURVE_SECP384R1;
    case HX509_EC_CURVE_P521: return HHSM_CURVE_P521;
    case HX509_EC_CURVE_SECP256K1: return HHSM_CURVE_SECP256K1;
    case HX509_EC_CURVE_BRAINPOOL_P256R1: return HHSM_CURVE_BRAINPOOL_P256R1;
    case HX509_EC_CURVE_BRAINPOOL_P384R1: return HHSM_CURVE_BRAINPOOL_P384R1;
    case HX509_EC_CURVE_BRAINPOOL_P512R1: return HHSM_CURVE_BRAINPOOL_P512R1;
    case HX509_EC_CURVE_C2PNB163V1: return HHSM_CURVE_C2PNB163V1;
    case HX509_EC_CURVE_C2PNB163V2: return HHSM_CURVE_C2PNB163V2;
    case HX509_EC_CURVE_C2PNB163V3: return HHSM_CURVE_C2PNB163V3;
    case HX509_EC_CURVE_C2PNB176V1: return HHSM_CURVE_C2PNB176V1;
    case HX509_EC_CURVE_C2TNB191V1: return HHSM_CURVE_C2TNB191V1;
    case HX509_EC_CURVE_C2TNB191V2: return HHSM_CURVE_C2TNB191V2;
    case HX509_EC_CURVE_C2TNB191V3: return HHSM_CURVE_C2TNB191V3;
    case HX509_EC_CURVE_C2PNB208W1: return HHSM_CURVE_C2PNB208W1;
    case HX509_EC_CURVE_C2TNB239V1: return HHSM_CURVE_C2TNB239V1;
    case HX509_EC_CURVE_C2TNB239V2: return HHSM_CURVE_C2TNB239V2;
    case HX509_EC_CURVE_C2TNB239V3: return HHSM_CURVE_C2TNB239V3;
    case HX509_EC_CURVE_C2PNB272W1: return HHSM_CURVE_C2PNB272W1;
    case HX509_EC_CURVE_C2PNB304W1: return HHSM_CURVE_C2PNB304W1;
    case HX509_EC_CURVE_C2TNB359V1: return HHSM_CURVE_C2TNB359V1;
    case HX509_EC_CURVE_C2PNB368W1: return HHSM_CURVE_C2PNB368W1;
    case HX509_EC_CURVE_C2TNB431R1: return HHSM_CURVE_C2TNB431R1;
    default: return HHSM_CURVE_NONE;
    }
}

static hhsm_curve_t hpkcs7_hsm_curve_from_gost(hgost_curve_id_t id)
{
    switch(id)
    {
    case HGOST_CURVE_GC256A: return HHSM_CURVE_GC256A;
    case HGOST_CURVE_GC256B: return HHSM_CURVE_GC256B;
    case HGOST_CURVE_GC256C: return HHSM_CURVE_GC256C;
    case HGOST_CURVE_GC256D: return HHSM_CURVE_GC256D;
    case HGOST_CURVE_GC512A: return HHSM_CURVE_GC512A;
    case HGOST_CURVE_GC512B: return HHSM_CURVE_GC512B;
    case HGOST_CURVE_GC512C: return HHSM_CURVE_GC512C;
    default: return HHSM_CURVE_NONE;
    }
}

static hhsm_curve_t hpkcs7_hsm_curve_from_dh_group(hdh_group_t group)
{
    switch(group)
    {
    case HDH_GROUP_FFDHE2048: return HHSM_CURVE_FFDHE2048;
    case HDH_GROUP_FFDHE3072: return HHSM_CURVE_FFDHE3072;
    case HDH_GROUP_FFDHE4096: return HHSM_CURVE_FFDHE4096;
    case HDH_GROUP_FFDHE6144: return HHSM_CURVE_FFDHE6144;
    case HDH_GROUP_FFDHE8192: return HHSM_CURVE_FFDHE8192;
    default: return HHSM_CURVE_NONE;
    }
}

static bool hpkcs7_recipient_rid_matches_info(const hpkcs7_recipient_identifier_t *rid,const hpkcs7_certificate_info_t *info)
{
    if((rid==NULL) || (info==NULL))
    {
        return false;
    }
    if(rid->type==HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL)
    {
        return (rid->issuer!=NULL) && (rid->issuer_length==info->issuer_length)
               && (info->issuer!=NULL) && (memcmp(rid->issuer,info->issuer,rid->issuer_length)==0)
               && (rid->serial_number!=NULL) && (rid->serial_number_length==info->serial_number_length)
               && (info->serial_number!=NULL) && (memcmp(rid->serial_number,info->serial_number,rid->serial_number_length)==0);
    }
    if(rid->type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
    {
        return info->has_subject_key_identifier && (rid->subject_key_identifier!=NULL)
               && (rid->subject_key_identifier_length==info->subject_key_identifier_length)
               && (info->subject_key_identifier!=NULL)
               && (memcmp(rid->subject_key_identifier,info->subject_key_identifier,rid->subject_key_identifier_length)==0);
    }
    return false;
}

static hpkcs7_status_t hpkcs7_key_trans_decrypt_cek(const hpkcs7_recipient_info_t *ri,const hpkcs7_recipient_decrypt_options_t *options,const hpkcs7_limits_t *limits,uint8_t *cek,size_t expected_cek_length,size_t *cek_length)
{
    if((ri==NULL) || (options==NULL) || (limits==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    const hpkcs7_key_trans_recipient_info_t *kt=&ri->content.key_trans;
    if(options->private_key==NULL)
    {
        return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
    }
    if((options->certificate!=NULL) || (options->certificate_length!=0U))
    {
        if((options->certificate==NULL) || (options->certificate_length==0U))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        hpkcs7_certificate_info_t cert_info;
        if(hpkcs7_internal_parse_certificate(options->certificate,options->certificate_length,limits,&cert_info)!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_CERTIFICATE;
        }
        if(!hpkcs7_recipient_rid_matches_info(&kt->rid,&cert_info))
        {
            return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
        }
    }
    if(kt->encrypted_key_length>limits->max_encrypted_key_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    const hx509_private_key_t *key=options->private_key;
    bool use_hsm=(key->hsm_key!=NULL);
    if(use_hsm && !hx509_hsm_key_binding_valid(key->hsm_key))
    {
        return HPKCS7_ERROR_POLICY_DENIED;
    }
    hpkcs7_status_t status=HPKCS7_OK;
    bool allow_weak=options->allow_weak_algorithms || (HPKCS7_ALLOW_WEAK_ALGORITHMS!=0);
    if(hpkcs7_alg_oid_equals(&kt->key_encryption_algorithm,hpkcs7_env_oid_rsa_encryption,sizeof(hpkcs7_env_oid_rsa_encryption)))
    {
        if(use_hsm)
        {
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
            uint8_t *buffer=(uint8_t *)hmalloc(limits->max_encrypted_key_length>0U?limits->max_encrypted_key_length:1U);
            if(buffer==NULL)
            {
                return HPKCS7_ERROR_ALLOCATION;
            }
            size_t buffer_length=0;
            hhsm_error_t err=hx509_hsm_key_decrypt(key->hsm_key,&params,kt->encrypted_key,kt->encrypted_key_length,
                                                   buffer,limits->max_encrypted_key_length,&buffer_length);
            if(err!=HHSM_OK)
            {
                hsecure_zero(buffer,limits->max_encrypted_key_length);
                hfree(buffer);
                return hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_OPERATION_FAILED);
            }
            if(buffer_length!=expected_cek_length)
            {
                status=HPKCS7_ERROR_DECRYPTION_FAILED;
            }
            else
            {
                memcpy(cek,buffer,buffer_length);
                *cek_length=buffer_length;
            }
            hsecure_zero(buffer,limits->max_encrypted_key_length);
            hfree(buffer);
            return status;
        }
        hrsa_key_t rsa;
        if(!hpkcs7_rsa_key_from_x509_private(key,&rsa))
        {
            return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
        }
        uint8_t *plaintext=NULL;
        size_t plaintext_length=0;
        status=hpkcs7_rsa_pkcs1_decrypt(&rsa,kt->encrypted_key,kt->encrypted_key_length,&plaintext,&plaintext_length,limits);
        hsecure_zero(&rsa,sizeof(rsa));
        if(status==HPKCS7_OK)
        {
            if(plaintext_length!=expected_cek_length)
            {
                status=HPKCS7_ERROR_DECRYPTION_FAILED;
            }
            else
            {
                memcpy(cek,plaintext,plaintext_length);
                *cek_length=plaintext_length;
            }
        }
        if(plaintext!=NULL)
        {
            hsecure_zero(plaintext,plaintext_length);
            hfree(plaintext);
        }
        return status;
    }
    if(hpkcs7_alg_oid_equals(&kt->key_encryption_algorithm,hpkcs7_env_oid_rsa_oaep,sizeof(hpkcs7_env_oid_rsa_oaep)))
    {
        hpkcs7_oaep_params_t oaep;
        status=hpkcs7_internal_parse_oaep_algorithm(&kt->key_encryption_algorithm,limits,&oaep);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if((status=hpkcs7_digest_weak_check(oaep.hash,allow_weak))==HPKCS7_OK)
        {
            status=hpkcs7_digest_weak_check(oaep.mgf_hash,allow_weak);
        }
        if(status!=HPKCS7_OK)
        {
            hpkcs7_internal_oaep_params_free(&oaep);
            return status;
        }
        if(use_hsm)
        {
            hhsm_mechanism_params_t params;
            hhsm_mechanism_params_init(&params);
            params.mechanism=HHSM_MECH_RSA_OAEP;
            hhsm_hash_algorithm_t hash_alg=HHSM_HASH_NONE;
            hhsm_hash_algorithm_t mgf_hash_alg=HHSM_HASH_NONE;
            if(!hpkcs7_mgf_hash_from_digest(oaep.hash,&hash_alg)
                    || !hpkcs7_mgf_hash_from_digest(oaep.mgf_hash,&mgf_hash_alg))
            {
                hpkcs7_internal_oaep_params_free(&oaep);
                return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
            }
            params.hash=hash_alg;
            params.mgf_hash=mgf_hash_alg;
            params.label=oaep.label;
            params.label_length=oaep.label_length;
            uint8_t *buffer=(uint8_t *)hmalloc(limits->max_encrypted_key_length>0U?limits->max_encrypted_key_length:1U);
            if(buffer==NULL)
            {
                hpkcs7_internal_oaep_params_free(&oaep);
                return HPKCS7_ERROR_ALLOCATION;
            }
            size_t buffer_length=0;
            hhsm_error_t err=hx509_hsm_key_decrypt(key->hsm_key,&params,kt->encrypted_key,kt->encrypted_key_length,
                                                   buffer,limits->max_encrypted_key_length,&buffer_length);
            if(err!=HHSM_OK)
            {
                status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_OPERATION_FAILED);
            }
            else if(buffer_length!=expected_cek_length)
            {
                status=HPKCS7_ERROR_DECRYPTION_FAILED;
            }
            else
            {
                memcpy(cek,buffer,buffer_length);
                *cek_length=buffer_length;
            }
            hsecure_zero(buffer,limits->max_encrypted_key_length);
            hfree(buffer);
            hpkcs7_internal_oaep_params_free(&oaep);
            return status;
        }
        hrsa_key_t rsa;
        if(!hpkcs7_rsa_key_from_x509_private(key,&rsa))
        {
            hpkcs7_internal_oaep_params_free(&oaep);
            return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
        }
        uint8_t *plaintext=NULL;
        size_t plaintext_length=0;
        status=hpkcs7_rsa_oaep_decrypt(&rsa,oaep.hash,oaep.mgf_hash,oaep.label,oaep.label_length,kt->encrypted_key,kt->encrypted_key_length,&plaintext,&plaintext_length,limits);
        hsecure_zero(&rsa,sizeof(rsa));
        if(status==HPKCS7_OK)
        {
            if(plaintext_length!=expected_cek_length)
            {
                status=HPKCS7_ERROR_DECRYPTION_FAILED;
            }
            else
            {
                memcpy(cek,plaintext,plaintext_length);
                *cek_length=plaintext_length;
            }
        }
        if(plaintext!=NULL)
        {
            hsecure_zero(plaintext,plaintext_length);
            hfree(plaintext);
        }
        hpkcs7_internal_oaep_params_free(&oaep);
        return status;
    }
    if(hpkcs7_alg_oid_equals(&kt->key_encryption_algorithm,hpkcs7_env_oid_rsa_kem,sizeof(hpkcs7_env_oid_rsa_kem)))
    {
        hpkcs7_rsa_kem_scheme_t scheme;
        status=hpkcs7_parse_rsa_kem_algorithm(&kt->key_encryption_algorithm,limits,&scheme);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        status=hpkcs7_digest_weak_check(scheme.hash,allow_weak);
        hhkdf_hash_t kdf_hash=HHKDF_HASH_SHA256;
        if((status==HPKCS7_OK) && !hpkcs7_hkdf_hash_from_digest(scheme.hash,&kdf_hash))
        {
            status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        size_t rsa_bytes=0;
        if(status==HPKCS7_OK)
        {
            hrsa_key_t rsa;
            if(use_hsm)
            {
                if((key->rsa_n==NULL) || (key->rsa_n_length==0U) || (key->rsa_n_length>sizeof(rsa.n)))
                {
                    return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                }
                memcpy(rsa.n,key->rsa_n,key->rsa_n_length);
                rsa.n_length=key->rsa_n_length;
                size_t bits=hrsa_key_bits(&rsa);
                rsa_bytes=hrsa_key_bytes(bits);
                if((bits==0U) || (rsa_bytes==0U))
                {
                    return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                }
            }
            else
            {
                if(!hpkcs7_rsa_key_from_x509_private(key,&rsa))
                {
                    return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                }
                size_t bits=hrsa_key_bits(&rsa);
                rsa_bytes=hrsa_key_bytes(bits);
            }
            if((rsa_bytes==0U) || (kt->encrypted_key_length<=rsa_bytes))
            {
                status=HPKCS7_ERROR_DECRYPTION_FAILED;
            }
            if(status==HPKCS7_OK)
            {
                uint8_t shared[HRSA_KEM_MAX_KEY_BYTES];
                memset(shared,0,sizeof(shared));
                size_t shared_length=sizeof(shared);
                const uint8_t *wrapped=kt->encrypted_key+rsa_bytes;
                size_t wrapped_length=kt->encrypted_key_length-rsa_bytes;
                if(use_hsm)
                {
                    hhsm_mechanism_params_t params;
                    hhsm_mechanism_params_init(&params);
                    params.mechanism=HHSM_MECH_RSA_RSASVE;
                    params.shared_secret=shared;
                    params.shared_secret_capacity=sizeof(shared);
                    size_t hsm_secret_length=sizeof(shared);
                    params.shared_secret_length=&hsm_secret_length;
                    uint8_t *dummy=(uint8_t *)hmalloc(1U);
                    if(dummy==NULL)
                    {
                        status=HPKCS7_ERROR_ALLOCATION;
                    }
                    else
                    {
                        size_t dummy_length=0;
                        hhsm_error_t err=hx509_hsm_key_use(key->hsm_key,HHSM_OPERATION_KIND_DECRYPT,&params,
                                                           kt->encrypted_key,rsa_bytes,NULL,0,dummy,0,&dummy_length);
                        hfree(dummy);
                        if(err!=HHSM_OK)
                        {
                            status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_OPERATION_FAILED);
                        }
                        else if(hsm_secret_length!=rsa_bytes)
                        {
                            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                        }
                        else
                        {
                            shared_length=hsm_secret_length;
                        }
                    }
                }
                else
                {
                    status=hpkcs7_rsa_kem_decapsulate(&rsa,kt->encrypted_key,rsa_bytes,shared,&shared_length,limits);
                }
                uint8_t kek[32];
                memset(kek,0,sizeof(kek));
                if((status==HPKCS7_OK) && (scheme.wrap.key_length>sizeof(kek)))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                if((status==HPKCS7_OK) && ((shared_length==0U)
                        || (hx963kdf(kdf_hash,shared,shared_length,NULL,0,kek,scheme.wrap.key_length)!=0)))
                {
                    status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
                }
                uint8_t unwrapped[64];
                size_t unwrapped_length=0;
                if((status==HPKCS7_OK) && (expected_cek_length<=sizeof(unwrapped)))
                {
                    status=hpkcs7_unwrap_cek(&scheme.wrap,kek,scheme.wrap.key_length,wrapped,wrapped_length,unwrapped,sizeof(unwrapped),&unwrapped_length);
                    if((status==HPKCS7_OK) && (unwrapped_length!=expected_cek_length))
                    {
                        status=HPKCS7_ERROR_DECRYPTION_FAILED;
                    }
                    if(status==HPKCS7_OK)
                    {
                        memcpy(cek,unwrapped,unwrapped_length);
                        *cek_length=unwrapped_length;
                    }
                }
                else if(status==HPKCS7_OK)
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                hsecure_zero(unwrapped,sizeof(unwrapped));
                hsecure_zero(kek,sizeof(kek));
                hsecure_zero(shared,sizeof(shared));
            }
            hsecure_zero(&rsa,sizeof(rsa));
        }
        return status;
    }
    return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
}

static hpkcs7_status_t hpkcs7_find_originator_spki(const hpkcs7_originator_identifier_t *originator,const hpkcs7_originator_info_t *originator_info,const hpkcs7_recipient_decrypt_options_t *options,const hpkcs7_limits_t *limits,const uint8_t **spki,size_t *spki_length)
{
    if((originator==NULL) || (options==NULL) || (limits==NULL) || (spki==NULL) || (spki_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *spki=NULL;
    *spki_length=0;
    if(originator->type==HPKCS7_ORIGINATOR_IDENTIFIER_KEY)
    {
        if((originator->originator_key==NULL) || (originator->originator_key_length==0U))
        {
            return HPKCS7_ERROR_MISSING;
        }
        *spki=originator->originator_key;
        *spki_length=originator->originator_key_length;
        return HPKCS7_OK;
    }
    if((originator_info!=NULL) && originator_info->has_certificates)
    {
        for(size_t i=0; i<originator_info->certificates.count; i++)
        {
            const hpkcs7_certificate_choice_t *choice=&originator_info->certificates.items[i];
            if(choice->type!=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE)
            {
                continue;
            }
            hpkcs7_certificate_info_t info;
            hpkcs7_status_t status=hpkcs7_internal_parse_certificate(choice->der,choice->der_length,limits,&info);
            if(status!=HPKCS7_OK)
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            if(originator->type==HPKCS7_ORIGINATOR_IDENTIFIER_ISSUER_AND_SERIAL)
            {
                if((originator->issuer!=NULL) && (originator->issuer_length==info.issuer_length)
                        && (info.issuer!=NULL) && (memcmp(originator->issuer,info.issuer,originator->issuer_length)==0)
                        && (originator->serial_number!=NULL) && (originator->serial_number_length==info.serial_number_length)
                        && (info.serial_number!=NULL) && (memcmp(originator->serial_number,info.serial_number,originator->serial_number_length)==0))
                {
                    *spki=info.subject_public_key_info;
                    *spki_length=info.subject_public_key_info_length;
                    return HPKCS7_OK;
                }
            }
            else if(originator->type==HPKCS7_ORIGINATOR_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
            {
                if(info.has_subject_key_identifier && (originator->subject_key_identifier!=NULL)
                        && (originator->subject_key_identifier_length==info.subject_key_identifier_length)
                        && (info.subject_key_identifier!=NULL)
                        && (memcmp(originator->subject_key_identifier,info.subject_key_identifier,originator->subject_key_identifier_length)==0))
                {
                    *spki=info.subject_public_key_info;
                    *spki_length=info.subject_public_key_info_length;
                    return HPKCS7_OK;
                }
            }
        }
    }
    if((options->extra_certificates!=NULL) && (options->extra_certificate_count>0U))
    {
        for(size_t i=0; i<options->extra_certificate_count; i++)
        {
            const hpkcs7_slice_t *slice=&options->extra_certificates[i];
            if((slice->data==NULL) || (slice->length==0U) || (slice->length>limits->max_input_length))
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            hpkcs7_certificate_info_t info;
            hpkcs7_status_t status=hpkcs7_internal_parse_certificate(slice->data,slice->length,limits,&info);
            if(status!=HPKCS7_OK)
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            bool match=false;
            if(originator->type==HPKCS7_ORIGINATOR_IDENTIFIER_ISSUER_AND_SERIAL)
            {
                match=(originator->issuer!=NULL) && (originator->issuer_length==info.issuer_length)
                      && (info.issuer!=NULL) && (memcmp(originator->issuer,info.issuer,originator->issuer_length)==0)
                      && (originator->serial_number!=NULL) && (originator->serial_number_length==info.serial_number_length)
                      && (info.serial_number!=NULL) && (memcmp(originator->serial_number,info.serial_number,originator->serial_number_length)==0);
            }
            else if(originator->type==HPKCS7_ORIGINATOR_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
            {
                match=info.has_subject_key_identifier && (originator->subject_key_identifier!=NULL)
                      && (originator->subject_key_identifier_length==info.subject_key_identifier_length)
                      && (info.subject_key_identifier!=NULL)
                      && (memcmp(originator->subject_key_identifier,info.subject_key_identifier,originator->subject_key_identifier_length)==0);
            }
            if(match)
            {
                *spki=info.subject_public_key_info;
                *spki_length=info.subject_public_key_info_length;
                return HPKCS7_OK;
            }
        }
    }
    return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
}

static hpkcs7_status_t hpkcs7_key_agree_decrypt_cek(const hpkcs7_recipient_info_t *ri,const hpkcs7_originator_info_t *originator_info,const hpkcs7_recipient_decrypt_options_t *options,const hpkcs7_limits_t *limits,uint8_t *cek,size_t expected_cek_length,size_t *cek_length)
{
    if((ri==NULL) || (options==NULL) || (limits==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    const hpkcs7_key_agree_recipient_info_t *ka=&ri->content.key_agree;
    const uint8_t *spki_data=NULL;
    size_t spki_length=0;
    hpkcs7_status_t status=hpkcs7_find_originator_spki(&ka->originator,originator_info,options,limits,&spki_data,&spki_length);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_spki_info_t spki;
    status=hpkcs7_parse_spki(spki_data,spki_length,limits,&spki);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_key_agreement_scheme_t scheme;
    status=hpkcs7_internal_resolve_key_agreement_algorithm(&ka->key_encryption_algorithm,limits,&scheme);
    if(status!=HPKCS7_OK)
    {
        hsecure_zero(&spki,sizeof(spki));
        return status;
    }
    if((scheme.is_dh && spki.type!=HPKCS7_SPKI_DH)
            || (scheme.is_gost && spki.type!=HPKCS7_SPKI_GOST)
            || (scheme.is_ecdh && spki.type!=HPKCS7_SPKI_EC && spki.type!=HPKCS7_SPKI_SM2
                    && spki.type!=HPKCS7_SPKI_X25519 && spki.type!=HPKCS7_SPKI_X448))
    {
        hsecure_zero(&spki,sizeof(spki));
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(options->agreement_algorithm!=HPKCS7_KEY_AGREEMENT_AUTO)
    {
        bool allowed_match=false;
        if((options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_HPKE) || (options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_KEM))
        {
            allowed_match=(spki.type==HPKCS7_SPKI_EC && hpkcs7_hpke_kem_id_from_type(spki.type,spki.ec_curve)!=0U)
                          || (spki.type==HPKCS7_SPKI_X25519) || (spki.type==HPKCS7_SPKI_X448);
        }
        else
        {
            allowed_match=(spki.type==HPKCS7_SPKI_EC && options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_ECDH)
                          || (spki.type==HPKCS7_SPKI_SM2 && options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_SM2)
                          || (spki.type==HPKCS7_SPKI_X25519 && options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_X25519)
                          || (spki.type==HPKCS7_SPKI_X448 && options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_X448)
                          || (spki.type==HPKCS7_SPKI_DH && options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_DH)
                          || (spki.type==HPKCS7_SPKI_GOST && options->agreement_algorithm==HPKCS7_KEY_AGREEMENT_GOST);
        }
        if(!allowed_match)
        {
            hsecure_zero(&spki,sizeof(spki));
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    const hx509_private_key_t *key=options->private_key;
    bool use_hsm=(key!=NULL && key->hsm_key!=NULL);
    if(use_hsm && !hx509_hsm_key_binding_valid(key->hsm_key))
    {
        hsecure_zero(&spki,sizeof(spki));
        return HPKCS7_ERROR_POLICY_DENIED;
    }
    bool allow_weak=options->allow_weak_algorithms || (HPKCS7_ALLOW_WEAK_ALGORITHMS!=0);
    uint8_t shared[HDH_MAX_KEY_BYTES];
    memset(shared,0,sizeof(shared));
    size_t shared_length=0;
    if(status==HPKCS7_OK)
    {
        if(scheme.is_hpke)
        {
            uint8_t enc_key[160];
            const uint8_t *enc_public=NULL;
            size_t enc_public_length=0;
            uint16_t kem_id=0;
            hx509_ec_curve_t curve=spki.ec_curve;
            status=hpkcs7_spki_get_hpke_public(&spki,enc_key,sizeof(enc_key),&enc_public,&enc_public_length,&kem_id,&curve);
            if((status==HPKCS7_OK) && (kem_id!=scheme.hpke_kem_id))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                const uint8_t *ukm=ka->has_user_keying_material?ka->user_keying_material:NULL;
                size_t ukm_length=ka->has_user_keying_material?ka->user_keying_material_length:0U;
                if(use_hsm)
                {
                    hhsm_hpke_params_t hpke_params;
                    hhsm_hpke_params_init(&hpke_params);
                    hpke_params.mode=HHSM_HPKE_MODE_BASE;
                    hpke_params.kem_id=scheme.hpke_kem_id;
                    hpke_params.kdf_id=scheme.hpke_kdf_id;
                    hpke_params.aead_id=scheme.hpke_aead_id;
                    hpke_params.info=ukm;
                    hpke_params.info_length=ukm_length;
                    hhsm_hpke_context_t *hpke_context=NULL;
                    hhsm_error_t err=hhsm_hpke_receiver_setup(key->hsm_key->session,key->hsm_key->key,NULL,&hpke_params,enc_public,enc_public_length,&hpke_context);
                    if(err!=HHSM_OK)
                    {
                        status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                    }
                    else
                    {
                        size_t export_length=scheme.wrap.key_length;
                        if(export_length>sizeof(shared))
                        {
                            status=HPKCS7_ERROR_INVALID_PARAMETERS;
                        }
                        else
                        {
                            err=hhsm_hpke_export(hpke_context,hpkcs7_hpke_export_context,sizeof(hpkcs7_hpke_export_context)-1U,shared,sizeof(shared),&export_length);
                            if(err!=HHSM_OK)
                            {
                                status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                            }
                            else if(export_length!=scheme.wrap.key_length)
                            {
                                status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                            }
                            else
                            {
                                shared_length=export_length;
                            }
                        }
                        hhsm_hpke_close(hpke_context);
                    }
                }
                else
                {
                    uint8_t secret_key[HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH];
                    memset(secret_key,0,sizeof(secret_key));
                    size_t secret_key_length=hhpke_kem_private_key_length(scheme.hpke_kem_id);
                    bool have_secret=false;
                    if(secret_key_length==0U || secret_key_length>sizeof(secret_key))
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                    else if(spki.type==HPKCS7_SPKI_EC)
                    {
                        if((key==NULL) || (key->ec_private_key==NULL) || (key->ec_private_key_length==0U)
                                || (key->ec_private_key_length>secret_key_length))
                        {
                            status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                        }
                        else if((key->ec_curve!=HX509_EC_CURVE_UNKNOWN) && (key->ec_curve!=curve))
                        {
                            status=HPKCS7_ERROR_INVALID_PARAMETERS;
                        }
                        else
                        {
                            memcpy(secret_key+secret_key_length-key->ec_private_key_length,key->ec_private_key,key->ec_private_key_length);
                            secret_key_length=hhpke_kem_private_key_length(scheme.hpke_kem_id);
                            have_secret=true;
                        }
                    }
                    else
                    {
                        if((options->raw_private_key!=NULL) && (options->raw_private_key_length==secret_key_length))
                        {
                            memcpy(secret_key,options->raw_private_key,secret_key_length);
                            have_secret=true;
                        }
                        else
                        {
                            status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                        }
                    }
                    if(status==HPKCS7_OK && have_secret)
                    {
                        hhpke_context_ex_t hpke_ctx;
                        memset(&hpke_ctx,0,sizeof(hpke_ctx));
                        if(!hhpke_setup_receiver_kem_ex(&hpke_ctx,enc_public,enc_public_length,secret_key,secret_key_length,
                                scheme.hpke_kem_id,HHPKE_MODE_BASE,scheme.hpke_kdf_id,scheme.hpke_aead_id,
                                NULL,0U,NULL,0U,ukm,ukm_length,NULL,0U))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else if((scheme.wrap.key_length>sizeof(shared))
                                || !hhpke_export_ex(&hpke_ctx,hpkcs7_hpke_export_context,sizeof(hpkcs7_hpke_export_context)-1U,shared,scheme.wrap.key_length))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else
                        {
                            shared_length=scheme.wrap.key_length;
                        }
                        hhpke_cleanup_ex(&hpke_ctx);
                    }
                    hsecure_zero(secret_key,sizeof(secret_key));
                }
            }
            hsecure_zero(enc_key,sizeof(enc_key));
        }
        else if(scheme.is_kem)
        {
            if(use_hsm)
            {
                status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
            }
            else
            {
                uint8_t enc_key[160];
                const uint8_t *enc_public=NULL;
                size_t enc_public_length=0;
                uint16_t kem_id=0;
                hx509_ec_curve_t curve=spki.ec_curve;
                status=hpkcs7_spki_get_hpke_public(&spki,enc_key,sizeof(enc_key),&enc_public,&enc_public_length,&kem_id,&curve);
                if(status==HPKCS7_OK)
                {
                    if(spki.type==HPKCS7_SPKI_EC)
                    {
                        hecdh_kem_curve_t ec_curve=HECDH_KEM_SECP256R1;
                        bool curve_ok=true;
                        if(curve==HX509_EC_CURVE_P256) ec_curve=HECDH_KEM_SECP256R1;
                        else if(curve==HX509_EC_CURVE_P384) ec_curve=HECDH_KEM_SECP384R1;
                        else if(curve==HX509_EC_CURVE_P521) ec_curve=HECDH_KEM_SECP521R1;
                        else curve_ok=false;
                        size_t curve_bytes=hpkcs7_ec_curve_bytes(curve);
                        if(!curve_ok || curve_bytes==0U || curve_bytes>66U)
                        {
                            status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                        }
                        else if((key==NULL) || (key->ec_private_key==NULL) || (key->ec_private_key_length==0U)
                                || (key->ec_private_key_length>curve_bytes))
                        {
                            status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                        }
                        else if((key->ec_curve!=HX509_EC_CURVE_UNKNOWN) && (key->ec_curve!=curve))
                        {
                            status=HPKCS7_ERROR_INVALID_PARAMETERS;
                        }
                        else
                        {
                            uint8_t scalar[66];
                            memset(scalar,0,sizeof(scalar));
                            memcpy(scalar+curve_bytes-key->ec_private_key_length,key->ec_private_key,key->ec_private_key_length);
                            shared_length=sizeof(shared);
                            if(!hecdh_kem_decapsulate(ec_curve,scalar,curve_bytes,enc_public,enc_public_length,shared,&shared_length))
                            {
                                status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                            }
                            hsecure_zero(scalar,sizeof(scalar));
                        }
                    }
                    else if(spki.type==HPKCS7_SPKI_X25519)
                    {
                        if((options->raw_private_key==NULL) || (options->raw_private_key_length!=HX25519_BYTES))
                        {
                            status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                        }
                        else if(!hx25519_kem_decapsulate(options->raw_private_key,enc_public,shared))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else
                        {
                            shared_length=HX25519_BYTES;
                        }
                    }
                    else if(spki.type==HPKCS7_SPKI_X448)
                    {
                        if((options->raw_private_key==NULL) || (options->raw_private_key_length!=HX448_BYTES))
                        {
                            status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                        }
                        else if(!hx448_kem_decapsulate(options->raw_private_key,enc_public,shared))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else
                        {
                            shared_length=HX448_BYTES;
                        }
                    }
                    else
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                }
                hsecure_zero(enc_key,sizeof(enc_key));
            }
        }
        else if(spki.type==HPKCS7_SPKI_EC)
        {
            hx509_ec_curve_t curve=spki.ec_curve;
            if((curve==HX509_EC_CURVE_UNKNOWN) && (key!=NULL) && (key->ec_curve!=HX509_EC_CURVE_UNKNOWN))
            {
                curve=key->ec_curve;
            }
            if((curve==HX509_EC_CURVE_UNKNOWN) && (options->certificate!=NULL) && (options->certificate_length>0U))
            {
                hpkcs7_certificate_info_t cert_info;
                if((hpkcs7_internal_parse_certificate(options->certificate,options->certificate_length,limits,&cert_info)==HPKCS7_OK)
                        && (cert_info.subject_public_key_info!=NULL))
                {
                    hpkcs7_spki_info_t cert_spki;
                    if((hpkcs7_parse_spki(cert_info.subject_public_key_info,cert_info.subject_public_key_info_length,limits,&cert_spki)==HPKCS7_OK)
                            && (cert_spki.type==HPKCS7_SPKI_EC))
                    {
                        curve=cert_spki.ec_curve;
                    }
                    hsecure_zero(&cert_spki,sizeof(cert_spki));
                }
            }
            size_t curve_bytes=hpkcs7_ec_curve_bytes(curve);
            uint8_t compressed[160];
            size_t compressed_length=sizeof(compressed);
            if((curve_bytes==0U) || (curve_bytes>66U)
                    || !hpkcs7_ec_normalize_peer(curve,spki.key_bytes,spki.key_length,compressed,&compressed_length))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                if(use_hsm)
                {
                    hhsm_curve_t hsm_curve=hpkcs7_hsm_curve_from_x509(curve);
                    if(hsm_curve==HHSM_CURVE_NONE)
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                    else
                    {
                        hhsm_mechanism_params_t params;
                        hhsm_mechanism_params_init(&params);
                        params.mechanism=HHSM_MECH_ECDH;
                        params.curve=hsm_curve;
                        size_t hsm_length=sizeof(shared);
                        hhsm_error_t err=hx509_hsm_key_agree(key->hsm_key,&params,compressed,compressed_length,shared,sizeof(shared),&hsm_length);
                        if(err!=HHSM_OK)
                        {
                            status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                        }
                        else if(hsm_length!=curve_bytes)
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else
                        {
                            shared_length=hsm_length;
                        }
                    }
                }
                else
                {
                    if((key==NULL) || (key->ec_private_key==NULL) || (key->ec_private_key_length==0U))
                    {
                        status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                    }
                    else if((key->ec_curve!=HX509_EC_CURVE_UNKNOWN) && (key->ec_curve!=curve))
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                    else
                    {
                        shared_length=curve_bytes;
                        if(!hpkcs7_ec_ecdh(curve,compressed,compressed_length,key->ec_private_key,key->ec_private_key_length,shared,&shared_length))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                    }
                }
            }
            hsecure_zero(compressed,sizeof(compressed));
        }
        else if(spki.type==HPKCS7_SPKI_SM2)
        {
            if(spki.key_length!=HSM2_PUBLIC_KEY_SIZE)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                if(use_hsm)
                {
                    hhsm_mechanism_params_t params;
                    hhsm_mechanism_params_init(&params);
                    params.mechanism=HHSM_MECH_SM2_ECDH;
                    size_t hsm_length=sizeof(shared);
                    hhsm_error_t err=hx509_hsm_key_agree(key->hsm_key,&params,spki.key_bytes,spki.key_length,shared,sizeof(shared),&hsm_length);
                    if(err!=HHSM_OK)
                    {
                        status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                    }
                    else if(hsm_length!=HSM2_BYTES)
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        shared_length=hsm_length;
                    }
                }
                else if((key==NULL) || (key->sm2_private_key==NULL) || (key->sm2_private_key_length!=HSM2_PRIVATE_KEY_SIZE))
                {
                    status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                }
                else
                {
                    hsm2_private_key_t priv;
                    hsm2_public_key_t peer;
                    memcpy(priv,key->sm2_private_key,sizeof(priv));
                    memcpy(peer,spki.key_bytes,sizeof(peer));
                    uint8_t shared_sm2[HSM2_BYTES];
                    if(hsm2_ecdh_keygen(&hsm2_curve_sm2,peer,priv,shared_sm2)==0)
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        memcpy(shared,shared_sm2,sizeof(shared_sm2));
                        shared_length=sizeof(shared_sm2);
                    }
                    hsecure_zero(priv,sizeof(priv));
                    hsecure_zero(peer,sizeof(peer));
                    hsecure_zero(shared_sm2,sizeof(shared_sm2));
                }
            }
        }
        else if(spki.type==HPKCS7_SPKI_X25519)
        {
            if(spki.key_length!=HX25519_BYTES)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                if(use_hsm)
                {
                    hhsm_mechanism_params_t params;
                    hhsm_mechanism_params_init(&params);
                    params.mechanism=HHSM_MECH_X25519;
                    size_t hsm_length=sizeof(shared);
                    hhsm_error_t err=hx509_hsm_key_agree(key->hsm_key,&params,spki.key_bytes,spki.key_length,shared,sizeof(shared),&hsm_length);
                    if(err!=HHSM_OK)
                    {
                        status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                    }
                    else if(hsm_length!=HX25519_BYTES)
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        shared_length=hsm_length;
                    }
                }
                else if((options->raw_private_key!=NULL) && (options->raw_private_key_length==HX25519_BYTES))
                {
                    if(!hx25519_kem_decapsulate(options->raw_private_key,spki.key_bytes,shared))
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        shared_length=HX25519_BYTES;
                    }
                }
                else
                {
                    status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                }
            }
        }
        else if(spki.type==HPKCS7_SPKI_X448)
        {
            if(spki.key_length!=HX448_BYTES)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                if(use_hsm)
                {
                    hhsm_mechanism_params_t params;
                    hhsm_mechanism_params_init(&params);
                    params.mechanism=HHSM_MECH_X448;
                    size_t hsm_length=sizeof(shared);
                    hhsm_error_t err=hx509_hsm_key_agree(key->hsm_key,&params,spki.key_bytes,spki.key_length,shared,sizeof(shared),&hsm_length);
                    if(err!=HHSM_OK)
                    {
                        status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                    }
                    else if(hsm_length!=HX448_BYTES)
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        shared_length=hsm_length;
                    }
                }
                else if((options->raw_private_key!=NULL) && (options->raw_private_key_length==HX448_BYTES))
                {
                    if(!hx448_kem_decapsulate(options->raw_private_key,spki.key_bytes,shared))
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        shared_length=HX448_BYTES;
                    }
                }
                else
                {
                    status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                }
            }
        }
        else if(spki.type==HPKCS7_SPKI_DH)
        {
            hdh_group_t group=(options->dh_group==0)?HDH_GROUP_FFDHE2048:options->dh_group;
            if(use_hsm)
            {
                hhsm_mechanism_params_t params;
                hhsm_mechanism_params_init(&params);
                params.mechanism=HHSM_MECH_DH;
                params.curve=hpkcs7_hsm_curve_from_dh_group(group);
                if(params.curve==HHSM_CURVE_NONE)
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                else
                {
                    size_t hsm_length=sizeof(shared);
                    hhsm_error_t err=hx509_hsm_key_agree(key->hsm_key,&params,spki.key_bytes,spki.key_length,shared,sizeof(shared),&hsm_length);
                    if(err!=HHSM_OK)
                    {
                        status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                    }
                    else
                    {
                        shared_length=hsm_length;
                    }
                }
            }
            else
            {
                hdh_params_t *params=(hdh_params_t *)hmalloc(sizeof(hdh_params_t));
                hdh_key_t *dh_key=(hdh_key_t *)hmalloc(sizeof(hdh_key_t));
                if((params==NULL) || (dh_key==NULL))
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    memset(params,0,sizeof(*params));
                    memset(dh_key,0,sizeof(*dh_key));
                    if((options->raw_private_key==NULL) || (options->raw_private_key_length==0U)
                            || (options->raw_private_key_length>HDH_MAX_KEY_BYTES))
                    {
                        status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                    }
                    else if(!hdh_get_group_params(group,params))
                    {
                        status=HPKCS7_ERROR_INVALID_PARAMETERS;
                    }
                    else
                    {
                        memcpy(dh_key->x,options->raw_private_key,options->raw_private_key_length);
                        dh_key->x_length=options->raw_private_key_length;
                        shared_length=sizeof(shared);
                        if(!hdh_shared_secret_ex(params,dh_key,spki.key_bytes,spki.key_length,shared,&shared_length,true))
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                    }
                    hsecure_zero(params,sizeof(*params));
                    hsecure_zero(dh_key,sizeof(*dh_key));
                }
                if(params!=NULL) hfree(params);
                if(dh_key!=NULL) hfree(dh_key);
            }
        }
        else if(spki.type==HPKCS7_SPKI_GOST)
        {
            const hgost_curve_t *gost_curve=hgost_curve_get(spki.gost_curve);
            size_t bytes=(gost_curve!=NULL)?gost_curve->bytes:0U;
            if((gost_curve==NULL) || (bytes!=32U && bytes!=64U) || (spki.key_length!=2U*bytes))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                if((!ka->has_user_keying_material) || (ka->user_keying_material_length==0U))
                {
                    status=HPKCS7_ERROR_MISSING;
                }
                else if(use_hsm)
                {
                    hhsm_mechanism_params_t params;
                    hhsm_mechanism_params_init(&params);
                    params.mechanism=HHSM_MECH_GOST_VKO;
                    params.curve=hpkcs7_hsm_curve_from_gost(spki.gost_curve);
                    params.ukm=ka->user_keying_material;
                    params.ukm_length=ka->user_keying_material_length;
                    size_t hsm_length=sizeof(shared);
                    hhsm_error_t err=hx509_hsm_key_agree(key->hsm_key,&params,spki.key_bytes,spki.key_length,shared,sizeof(shared),&hsm_length);
                    if(err!=HHSM_OK)
                    {
                        status=hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
                    }
                    else if(hsm_length!=(bytes==32U?32U:64U))
                    {
                        status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                    }
                    else
                    {
                        shared_length=hsm_length;
                    }
                }
                else
                {
                    const uint8_t *provided_priv=NULL;
                    if((key!=NULL) && (key->gost_private_key!=NULL) && (key->gost_private_key_length==bytes))
                    {
                        provided_priv=key->gost_private_key;
                    }
                    else if((options->raw_private_key!=NULL) && (options->raw_private_key_length==bytes))
                    {
                        provided_priv=options->raw_private_key;
                    }
                    if(provided_priv==NULL)
                    {
                        status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
                    }
                    else
                    {
                        uint8_t priv_le[64];
                        for(size_t i=0; i<bytes; i++)
                        {
                            priv_le[i]=provided_priv[bytes-1U-i];
                        }
                        uint8_t vko[64];
                        bool ok=false;
                        if(bytes==32U)
                        {
                            ok=hgost_vko_gost3410_2012_256(gost_curve,priv_le,spki.key_bytes,ka->user_keying_material,ka->user_keying_material_length,vko);
                            shared_length=32U;
                        }
                        else
                        {
                            ok=hgost_vko_gost3410_2012_512(gost_curve,priv_le,spki.key_bytes,ka->user_keying_material,ka->user_keying_material_length,vko);
                            shared_length=64U;
                        }
                        if(!ok)
                        {
                            status=HPKCS7_ERROR_KEY_AGREEMENT_FAILED;
                        }
                        else
                        {
                            memcpy(shared,vko,shared_length);
                        }
                        hsecure_zero(priv_le,sizeof(priv_le));
                        hsecure_zero(vko,sizeof(vko));
                    }
                }
            }
        }
        else
        {
            status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
    }
    uint8_t kek[32];
    memset(kek,0,sizeof(kek));
    if((status==HPKCS7_OK) && (scheme.wrap.key_length>sizeof(kek)))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        const uint8_t *ukm=ka->has_user_keying_material?ka->user_keying_material:NULL;
        size_t ukm_length=ka->has_user_keying_material?ka->user_keying_material_length:0U;
        status=hpkcs7_derive_agreement_kek(&scheme,ukm,ukm_length,shared,shared_length,allow_weak,kek,scheme.wrap.key_length,limits);
    }
    hsecure_zero(shared,sizeof(shared));
    if(status==HPKCS7_OK)
    {
        hpkcs7_certificate_info_t recipient_info;
        bool has_recipient_info=false;
        if((options->certificate!=NULL) || (options->certificate_length!=0U))
        {
            if((options->certificate==NULL) || (options->certificate_length==0U)
                    || (hpkcs7_internal_parse_certificate(options->certificate,options->certificate_length,limits,&recipient_info)!=HPKCS7_OK))
            {
                hsecure_zero(kek,sizeof(kek));
                hsecure_zero(&spki,sizeof(spki));
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            has_recipient_info=true;
        }
        bool matched=false;
        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
        for(size_t i=0; i<ka->recipient_encrypted_key_count; i++)
        {
            const hpkcs7_recipient_encrypted_key_t *rek=&ka->recipient_encrypted_keys[i];
            if(has_recipient_info && !hpkcs7_recipient_rid_matches_info(&rek->rid,&recipient_info))
            {
                continue;
            }
            matched=true;
            if(rek->encrypted_key_length>limits->max_encrypted_key_length)
            {
                status=HPKCS7_ERROR_TOO_LARGE;
                break;
            }
            uint8_t candidate[64];
            memset(candidate,0,sizeof(candidate));
            size_t candidate_length=0;
            hpkcs7_status_t unwrap_status=HPKCS7_OK;
            if(expected_cek_length<=sizeof(candidate))
            {
                unwrap_status=hpkcs7_unwrap_cek(&scheme.wrap,kek,scheme.wrap.key_length,rek->encrypted_key,rek->encrypted_key_length,candidate,sizeof(candidate),&candidate_length);
            }
            else
            {
                unwrap_status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if((unwrap_status==HPKCS7_OK) && (candidate_length==expected_cek_length))
            {
                memcpy(cek,candidate,candidate_length);
                *cek_length=candidate_length;
                hsecure_zero(candidate,sizeof(candidate));
                status=HPKCS7_OK;
                break;
            }
            hsecure_zero(candidate,sizeof(candidate));
        }
        if((status!=HPKCS7_OK) && !matched)
        {
            status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
        }
    }
    hsecure_zero(kek,sizeof(kek));
    hsecure_zero(&spki,sizeof(spki));
    return status;
}

static hpkcs7_status_t hpkcs7_kek_decrypt_cek(const hpkcs7_recipient_info_t *ri,const hpkcs7_recipient_decrypt_options_t *options,const hpkcs7_limits_t *limits,uint8_t *cek,size_t expected_cek_length,size_t *cek_length)
{
    if((ri==NULL) || (options==NULL) || (limits==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    const hpkcs7_kek_recipient_info_t *kek_info=&ri->content.kek;
    if((options->kek==NULL) || (options->kek_length==0U))
    {
        return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
    }
    if((options->key_identifier!=NULL) || (options->key_identifier_length!=0U))
    {
        if((options->key_identifier==NULL) || (options->key_identifier_length==0U))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if((kek_info->kekid.key_identifier==NULL)
                || (options->key_identifier_length!=kek_info->kekid.key_identifier_length)
                || (memcmp(options->key_identifier,kek_info->kekid.key_identifier,options->key_identifier_length)!=0))
        {
            return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
        }
    }
    hpkcs7_key_wrap_info_t wrap_info;
    hpkcs7_status_t status=hpkcs7_internal_resolve_key_wrap_algorithm(&kek_info->key_encryption_algorithm,limits,&wrap_info);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(options->kek_length!=wrap_info.key_length)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(expected_cek_length>64U)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    uint8_t candidate[64];
    memset(candidate,0,sizeof(candidate));
    size_t candidate_length=0;
    status=hpkcs7_unwrap_cek(&wrap_info,options->kek,options->kek_length,
                             kek_info->encrypted_key,kek_info->encrypted_key_length,
                             candidate,sizeof(candidate),&candidate_length);
    if((status==HPKCS7_OK) && (candidate_length==expected_cek_length))
    {
        memcpy(cek,candidate,candidate_length);
        *cek_length=candidate_length;
    }
    else if(status==HPKCS7_OK)
    {
        status=HPKCS7_ERROR_DECRYPTION_FAILED;
    }
    hsecure_zero(candidate,sizeof(candidate));
    return status;
}

static hpkcs7_status_t hpkcs7_password_decrypt_cek(const hpkcs7_recipient_info_t *ri,const hpkcs7_recipient_decrypt_options_t *options,const hpkcs7_limits_t *limits,uint8_t *cek,size_t expected_cek_length,size_t *cek_length)
{
    if((ri==NULL) || (options==NULL) || (limits==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    const hpkcs7_password_recipient_info_t *pw=&ri->content.password;
    if((options->password==NULL) || (options->password_length==0U))
    {
        return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
    }
    if(options->password_length>limits->max_password_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(!pw->has_key_derivation_algorithm)
    {
        return HPKCS7_ERROR_MISSING;
    }
    bool allow_weak=options->allow_weak_algorithms || (HPKCS7_ALLOW_WEAK_ALGORITHMS!=0);
    hpkcs7_pbkdf2_params_t kdf;
    hpkcs7_status_t status=hpkcs7_internal_parse_pbkdf2_algorithm(&pw->key_derivation_algorithm,limits,&kdf);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hx509_digest_algorithm_t digest=hpkcs7_digest_from_pbkdf2_hash(kdf.prf);
    status=hpkcs7_digest_weak_check(digest,allow_weak);
    hpkcs7_algorithm_identifier_t inner;
    hpkcs7_algorithm_identifier_init(&inner);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_parse_pwri_kek_algorithm(&pw->key_encryption_algorithm,limits,&inner);
    }
    hpkcs7_content_cipher_params_t cipher_params;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_content_cipher(&inner,limits,&cipher_params);
        if((status==HPKCS7_OK) && cipher_params.aead)
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    hpkcs7_algorithm_identifier_free(&inner);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_internal_pbkdf2_params_free(&kdf);
        return status;
    }
    uint8_t kek[32];
    memset(kek,0,sizeof(kek));
    if(cipher_params.key_length>sizeof(kek))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        if(hpbkdf2(kdf.prf,options->password,options->password_length,kdf.salt,kdf.salt_length,kdf.iterations,kek,cipher_params.key_length)!=0)
        {
            status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
    }
    if((status==HPKCS7_OK) && (expected_cek_length<=64U))
    {
        uint8_t candidate[64];
        memset(candidate,0,sizeof(candidate));
        size_t candidate_length=0;
        status=hpkcs7_pwri_unwrap_key(kek,cipher_params.key_length,cipher_params.iv,
                                      pw->encrypted_key,pw->encrypted_key_length,
                                      candidate,sizeof(candidate),&candidate_length);
        if((status==HPKCS7_OK) && (candidate_length==expected_cek_length))
        {
            memcpy(cek,candidate,candidate_length);
            *cek_length=candidate_length;
        }
        else if(status==HPKCS7_OK)
        {
            status=HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        hsecure_zero(candidate,sizeof(candidate));
    }
    else if(status==HPKCS7_OK)
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hsecure_zero(kek,sizeof(kek));
    hpkcs7_internal_pbkdf2_params_free(&kdf);
    return status;
}

static hpkcs7_status_t hpkcs7_kem_decrypt_cek(const hpkcs7_recipient_info_t *ri,const hpkcs7_recipient_decrypt_options_t *options,const hpkcs7_limits_t *limits,uint8_t *cek,size_t expected_cek_length,size_t *cek_length)
{
    if((ri==NULL) || (options==NULL) || (limits==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    const hpkcs7_kem_recipient_info_t *kem=&ri->content.other;
    if((options->certificate!=NULL) || (options->certificate_length!=0U))
    {
        if((options->certificate==NULL) || (options->certificate_length==0U))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        hpkcs7_certificate_info_t cert_info;
        if(hpkcs7_internal_parse_certificate(options->certificate,options->certificate_length,limits,&cert_info)!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_CERTIFICATE;
        }
        if(!hpkcs7_recipient_rid_matches_info(&kem->rid,&cert_info))
        {
            return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
        }
    }
    else if((options->extra_certificates!=NULL) && (options->extra_certificate_count>0U))
    {
        bool matched=false;
        for(size_t i=0; i<options->extra_certificate_count; i++)
        {
            const hpkcs7_slice_t *slice=&options->extra_certificates[i];
            if((slice->data==NULL) || (slice->length==0U) || (slice->length>limits->max_input_length))
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            hpkcs7_certificate_info_t cert_info;
            if(hpkcs7_internal_parse_certificate(slice->data,slice->length,limits,&cert_info)!=HPKCS7_OK)
            {
                return HPKCS7_ERROR_INVALID_CERTIFICATE;
            }
            if(hpkcs7_recipient_rid_matches_info(&kem->rid,&cert_info))
            {
                matched=true;
                break;
            }
        }
        if(!matched)
        {
            return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
        }
    }
    hpkcs7_kem_algorithm_t kem_algorithm=HPKCS7_KEM_ALGORITHM_NONE;
    hpkcs7_status_t status=hpkcs7_internal_resolve_kem_algorithm(&kem->kem,limits,&kem_algorithm);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_kem_params_t kem_params;
    if(!hpkcs7_kem_params(kem_algorithm,&kem_params)
            || (kem->kem_ciphertext_length!=kem_params.ciphertext_bytes))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
    status=hpkcs7_internal_resolve_kem_kdf(&kem->kdf,limits,&digest);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hhkdf_hash_t kdf_hash=HHKDF_HASH_SHA256;
    if(!hpkcs7_hkdf_hash_from_digest(digest,&kdf_hash))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    hpkcs7_key_wrap_info_t wrap_info;
    memset(&wrap_info,0,sizeof(wrap_info));
    status=hpkcs7_internal_resolve_key_wrap_algorithm(&kem->wrap,limits,&wrap_info);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((kem->kek_length!=wrap_info.key_length) || (wrap_info.key_length>32U))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(!kem->has_ukm && ((kem->ukm!=NULL) || (kem->ukm_length!=0U)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(kem->has_ukm && (kem->ukm_length>0U) && (kem->ukm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint8_t shared[HMLKEM1024_SHARED_SECRET_BYTES];
    memset(shared,0,sizeof(shared));
    if(kem_params.shared_secret_bytes>sizeof(shared))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if((options->private_key!=NULL) && (options->private_key->hsm_key!=NULL))
    {
        const hx509_private_key_t *key=options->private_key;
        if(!hx509_hsm_key_binding_valid(key->hsm_key))
        {
            return HPKCS7_ERROR_POLICY_DENIED;
        }
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_ML_KEM;
        params.variant=kem_params.hsm_variant;
        size_t shared_length=sizeof(shared);
        params.shared_secret=shared;
        params.shared_secret_capacity=sizeof(shared);
        params.shared_secret_length=&shared_length;
        uint8_t *dummy=(uint8_t *)hmalloc(1U);
        if(dummy==NULL)
        {
            return HPKCS7_ERROR_ALLOCATION;
        }
        size_t dummy_length=0U;
        hhsm_error_t err=hx509_hsm_key_use(key->hsm_key,HHSM_OPERATION_KIND_DECRYPT,&params,
                                           kem->kem_ciphertext,kem->kem_ciphertext_length,
                                           NULL,0U,dummy,0U,&dummy_length);
        hfree(dummy);
        if(err!=HHSM_OK)
        {
            hsecure_zero(shared,sizeof(shared));
            return hpkcs7_hsm_error_to_status(err,HPKCS7_ERROR_KEY_OPERATION_FAILED);
        }
        if(shared_length!=kem_params.shared_secret_bytes)
        {
            hsecure_zero(shared,sizeof(shared));
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
    }
    else if((options->raw_private_key!=NULL) && (options->raw_private_key_length==kem_params.secret_key_bytes))
    {
        bool ok=false;
        if(kem_algorithm==HPKCS7_KEM_ALGORITHM_ML_KEM_512) ok=hmlkem512_decaps(shared,kem->kem_ciphertext,options->raw_private_key);
        else if(kem_algorithm==HPKCS7_KEM_ALGORITHM_ML_KEM_768) ok=hmlkem768_decaps(shared,kem->kem_ciphertext,options->raw_private_key);
        else ok=hmlkem1024_decaps(shared,kem->kem_ciphertext,options->raw_private_key);
        if(!ok)
        {
            hsecure_zero(shared,sizeof(shared));
            return HPKCS7_ERROR_KEY_OPERATION_FAILED;
        }
    }
    else
    {
        return HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
    }
    hpkcs7_buffer_t other_info;
    hpkcs7_buffer_init(&other_info);
    status=hpkcs7_build_kem_other_info(&kem->wrap,kem->kek_length,
            kem->has_ukm?kem->ukm:NULL,kem->has_ukm?kem->ukm_length:0U,
            kem->has_ukm,&other_info,limits);
    uint8_t kek[32];
    memset(kek,0,sizeof(kek));
    if((status==HPKCS7_OK)
            && (hhkdf(kdf_hash,NULL,0U,shared,kem_params.shared_secret_bytes,other_info.data,other_info.length,kek,wrap_info.key_length)!=0))
    {
        status=HPKCS7_ERROR_KEY_OPERATION_FAILED;
    }
    uint8_t candidate[64];
    memset(candidate,0,sizeof(candidate));
    size_t candidate_length=0U;
    if(status==HPKCS7_OK)
    {
        if(expected_cek_length<=sizeof(candidate))
        {
            status=hpkcs7_unwrap_cek(&wrap_info,kek,wrap_info.key_length,
                                     kem->encrypted_key,kem->encrypted_key_length,
                                     candidate,sizeof(candidate),&candidate_length);
            if((status==HPKCS7_OK) && (candidate_length!=expected_cek_length))
            {
                status=HPKCS7_ERROR_DECRYPTION_FAILED;
            }
            if(status==HPKCS7_OK)
            {
                memcpy(cek,candidate,candidate_length);
                *cek_length=candidate_length;
            }
        }
        else
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    hsecure_zero(candidate,sizeof(candidate));
    hsecure_zero(kek,sizeof(kek));
    hsecure_zero(shared,sizeof(shared));
    hpkcs7_buffer_free(&other_info);
    return status;
}

static hpkcs7_status_t hpkcs7_decrypt_recipient_set(const hpkcs7_recipient_info_set_t *set,const hpkcs7_originator_info_t *originator_info,const hpkcs7_recipient_decrypt_options_t *options,const hpkcs7_limits_t *limits,uint8_t *cek,size_t expected_cek_length,size_t *cek_length)
{
    if((set==NULL) || (options==NULL) || (limits==NULL) || (cek==NULL) || (cek_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *cek_length=0;
    if((set->count==0U) || (set->items==NULL))
    {
        return HPKCS7_ERROR_MISSING;
    }
    size_t start=0;
    size_t end=set->count;
    if(options->use_recipient_index)
    {
        if(options->recipient_index>=set->count)
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        start=options->recipient_index;
        end=start+1U;
    }
    bool attempted=false;
    hpkcs7_status_t last_status=HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
    for(size_t i=start; i<end; i++)
    {
        const hpkcs7_recipient_info_t *ri=&set->items[i];
        uint8_t candidate[64];
        memset(candidate,0,sizeof(candidate));
        size_t candidate_length=0;
        hpkcs7_status_t status=HPKCS7_OK;
        if(expected_cek_length>sizeof(candidate))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        else if(ri->type==HPKCS7_RECIPIENT_INFO_KEY_TRANS)
        {
            status=hpkcs7_key_trans_decrypt_cek(ri,options,limits,candidate,expected_cek_length,&candidate_length);
        }
        else if(ri->type==HPKCS7_RECIPIENT_INFO_KEY_AGREE)
        {
            status=hpkcs7_key_agree_decrypt_cek(ri,originator_info,options,limits,candidate,expected_cek_length,&candidate_length);
        }
        else if(ri->type==HPKCS7_RECIPIENT_INFO_KEK)
        {
            status=hpkcs7_kek_decrypt_cek(ri,options,limits,candidate,expected_cek_length,&candidate_length);
        }
        else if(ri->type==HPKCS7_RECIPIENT_INFO_PASSWORD)
        {
            status=hpkcs7_password_decrypt_cek(ri,options,limits,candidate,expected_cek_length,&candidate_length);
        }
        else if(ri->type==HPKCS7_RECIPIENT_INFO_OTHER)
        {
            status=hpkcs7_kem_decrypt_cek(ri,options,limits,candidate,expected_cek_length,&candidate_length);
        }
        else
        {
            status=HPKCS7_ERROR_UNSUPPORTED;
        }
        if((status==HPKCS7_OK) && (candidate_length==expected_cek_length))
        {
            memcpy(cek,candidate,candidate_length);
            *cek_length=candidate_length;
            hsecure_zero(candidate,sizeof(candidate));
            return HPKCS7_OK;
        }
        if(status==HPKCS7_OK)
        {
            status=HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        hsecure_zero(candidate,sizeof(candidate));
        if(status!=HPKCS7_ERROR_RECIPIENT_NOT_FOUND)
        {
            attempted=true;
            last_status=status;
        }
    }
    return attempted?last_status:HPKCS7_ERROR_RECIPIENT_NOT_FOUND;
}

static hpkcs7_status_t hpkcs7_copy_plaintext_output(const hpkcs7_cipher_output_t *decrypted,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    if((decrypted==NULL) || (plaintext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(plaintext==NULL)
    {
        if(plaintext_capacity!=0U)
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        *plaintext_length=decrypted->length;
        return HPKCS7_OK;
    }
    if(plaintext_capacity<decrypted->length)
    {
        return HPKCS7_ERROR_BUFFER_TOO_SMALL;
    }
    if(decrypted->length>0U)
    {
        if(decrypted->data==NULL)
        {
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
        memcpy(plaintext,decrypted->data,decrypted->length);
    }
    *plaintext_length=decrypted->length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_enveloped_decrypt_common(const hpkcs7_recipient_info_set_t *recipients,const hpkcs7_originator_info_t *originator_info,const hpkcs7_encrypted_content_info_t *content_info,const hpkcs7_attributes_t *auth_attributes,bool has_auth_attributes,const uint8_t *mac,size_t mac_length,bool is_auth,const hpkcs7_recipient_decrypt_options_t *options,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits)
{
    if((recipients==NULL) || (content_info==NULL) || (options==NULL) || (plaintext_length==NULL) || (limits==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((plaintext==NULL) && (plaintext_capacity!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!content_info->has_encrypted_content)
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    hpkcs7_status_t status=hpkcs7_internal_resolve_content_cipher(&content_info->content_encryption_algorithm,limits,&cipher_params);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(is_auth)
    {
        if(!cipher_params.aead)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if((mac==NULL) || (mac_length==0U) || (mac_length!=cipher_params.tag_length))
        {
            return HPKCS7_ERROR_DECRYPTION_FAILED;
        }
    }
    else if(cipher_params.aead)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    uint8_t cek[64];
    memset(cek,0,sizeof(cek));
    size_t cek_length=0;
    status=hpkcs7_decrypt_recipient_set(recipients,originator_info,options,limits,cek,cipher_params.key_length,&cek_length);
    if((status==HPKCS7_OK) && (cek_length!=cipher_params.key_length))
    {
        status=HPKCS7_ERROR_DECRYPTION_FAILED;
    }
    hpkcs7_buffer_t aad;
    hpkcs7_buffer_init(&aad);
    if((status==HPKCS7_OK) && is_auth && has_auth_attributes)
    {
        if(auth_attributes==NULL)
        {
            status=HPKCS7_ERROR_INVALID_ATTRIBUTE;
        }
        else
        {
            status=hpkcs7_internal_validate_unsigned_attributes(auth_attributes,limits);
            if(status==HPKCS7_OK)
            {
                size_t der_length=0;
                status=hpkcs7_attributes_encode(auth_attributes,NULL,0,&der_length,limits);
                if(status==HPKCS7_OK)
                {
                    uint8_t *der=(uint8_t *)hmalloc(der_length);
                    if(der==NULL)
                    {
                        status=HPKCS7_ERROR_ALLOCATION;
                    }
                    else
                    {
                        size_t encoded_length=der_length;
                        status=hpkcs7_attributes_encode(auth_attributes,der,der_length,&encoded_length,limits);
                        if(status==HPKCS7_OK)
                        {
                            status=hpkcs7_buffer_append(&aad,der,encoded_length);
                        }
                        hsecure_zero(der,der_length);
                        hfree(der);
                    }
                }
            }
        }
    }
    hpkcs7_cipher_output_t decrypted;
    hpkcs7_cipher_output_init(&decrypted);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_content_decrypt_with_key(&cipher_params,cek,cek_length,
                                              (aad.length>0U)?aad.data:NULL,aad.length,
                                              content_info->encrypted_content,content_info->encrypted_content_length,
                                              is_auth?mac:NULL,mac_length,&decrypted,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_copy_plaintext_output(&decrypted,plaintext,plaintext_capacity,plaintext_length);
    }
    hpkcs7_cipher_output_free(&decrypted);
    hpkcs7_buffer_free(&aad);
    hsecure_zero(cek,sizeof(cek));
    return status;
}

hpkcs7_status_t hpkcs7_enveloped_data_decrypt(const uint8_t *der,size_t der_length,const hpkcs7_recipient_decrypt_options_t *options,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits)
{
    if((der==NULL) || (der_length==0U) || (options==NULL) || (plaintext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((plaintext==NULL) && (plaintext_capacity!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL) effective=*limits;
    else hpkcs7_limits_init(&effective);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_info_t content_info;
    hpkcs7_content_info_init(&content_info);
    hpkcs7_status_t status=hpkcs7_content_info_parse(der,der_length,&effective,&content_info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        return status;
    }
    if(content_info.known_type==HPKCS7_CONTENT_TYPE_ENVELOPED_DATA)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_t data;
        status=hpkcs7_enveloped_data_parse(der,der_length,&effective,&data);
        if(status==HPKCS7_OK)
        {
            const hpkcs7_originator_info_t *originator=data.has_originator_info?&data.originator_info:NULL;
            status=hpkcs7_enveloped_decrypt_common(&data.recipient_infos,originator,&data.encrypted_content_info,
                                                   NULL,false,NULL,0U,false,options,plaintext,plaintext_capacity,plaintext_length,&effective);
            hpkcs7_enveloped_data_free(&data);
        }
        return status;
    }
    if(content_info.known_type==HPKCS7_CONTENT_TYPE_AUTH_ENVELOPED_DATA)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_t data;
        status=hpkcs7_auth_enveloped_data_parse(der,der_length,&effective,&data);
        if(status==HPKCS7_OK)
        {
            const hpkcs7_originator_info_t *originator=data.has_originator_info?&data.originator_info:NULL;
            status=hpkcs7_enveloped_decrypt_common(&data.recipient_infos,originator,&data.encrypted_content_info,
                                                   &data.auth_attributes,data.has_auth_attributes,
                                                   data.mac,data.mac_length,true,options,plaintext,plaintext_capacity,plaintext_length,&effective);
            hpkcs7_auth_enveloped_data_free(&data);
        }
        return status;
    }
    hpkcs7_content_info_free(&content_info);
    return HPKCS7_ERROR_UNEXPECTED_TAG;
}

hpkcs7_status_t hpkcs7_enveloped_data_decrypt_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_recipient_decrypt_options_t *options,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits)
{
    if((pem==NULL) || (pem_length==0U) || (options==NULL) || (plaintext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL) effective=*limits;
    else hpkcs7_limits_init(&effective);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_pem_decode(pem,pem_length,expected_label,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((der_length==0U) || (der_length>effective.max_input_length))
    {
        return (der_length==0U)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_pem_decode(pem,pem_length,expected_label,der,der_length,&der_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_enveloped_data_decrypt(der,der_length,options,plaintext,plaintext_capacity,plaintext_length,&effective);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    return status;
}

hpkcs7_status_t hpkcs7_encrypted_data_decrypt(const uint8_t *der,size_t der_length,const uint8_t *key,size_t key_length,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits)
{
    if((der==NULL) || (der_length==0U) || (key==NULL) || (key_length==0U) || (plaintext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((plaintext==NULL) && (plaintext_capacity!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL) effective=*limits;
    else hpkcs7_limits_init(&effective);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_info_t content_info;
    hpkcs7_content_info_init(&content_info);
    hpkcs7_status_t status=hpkcs7_content_info_parse(der,der_length,&effective,&content_info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        return status;
    }
    if(content_info.known_type!=HPKCS7_CONTENT_TYPE_ENCRYPTED_DATA)
    {
        hpkcs7_content_info_free(&content_info);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_content_info_free(&content_info);
    hpkcs7_encrypted_data_t data;
    status=hpkcs7_encrypted_data_parse(der,der_length,&effective,&data);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!data.encrypted_content_info.has_encrypted_content)
    {
        hpkcs7_encrypted_data_free(&data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    status=hpkcs7_internal_resolve_content_cipher(&data.encrypted_content_info.content_encryption_algorithm,&effective,&cipher_params);
    if((status==HPKCS7_OK) && cipher_params.aead)
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if((status==HPKCS7_OK) && (key_length!=cipher_params.key_length))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_cipher_output_t decrypted;
    hpkcs7_cipher_output_init(&decrypted);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_content_decrypt_with_key(&cipher_params,key,key_length,NULL,0U,
                                              data.encrypted_content_info.encrypted_content,data.encrypted_content_info.encrypted_content_length,
                                              NULL,0U,&decrypted,&effective);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_copy_plaintext_output(&decrypted,plaintext,plaintext_capacity,plaintext_length);
    }
    hpkcs7_cipher_output_free(&decrypted);
    hpkcs7_encrypted_data_free(&data);
    return status;
}

hpkcs7_status_t hpkcs7_encrypted_data_decrypt_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const uint8_t *key,size_t key_length,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits)
{
    if((pem==NULL) || (pem_length==0U) || (key==NULL) || (key_length==0U) || (plaintext_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective;
    if(limits!=NULL) effective=*limits;
    else hpkcs7_limits_init(&effective);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_pem_decode(pem,pem_length,expected_label,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((der_length==0U) || (der_length>effective.max_input_length))
    {
        return (der_length==0U)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_pem_decode(pem,pem_length,expected_label,der,der_length,&der_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_encrypted_data_decrypt(der,der_length,key,key_length,plaintext,plaintext_capacity,plaintext_length,&effective);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    return status;
}
