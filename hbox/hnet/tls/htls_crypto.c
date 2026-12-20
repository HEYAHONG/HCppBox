/***************************************************************
 * Name:      htls_crypto.c
 * Purpose:   实现htls密码学相关功能
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"
#include "stdio.h"

static bool htls_hmac_sha1(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t length1,const uint8_t *data2,size_t length2,uint8_t *output)
{
    hhmac_sha1_context_t context;
    if(hhmac_sha1_starts(&context,key,key_length)!=0)
    {
        return false;
    }
    if((length1 > 0) && (hhmac_sha1_update(&context,data1,length1)!=0))
    {
        return false;
    }
    if((length2 > 0) && (hhmac_sha1_update(&context,data2,length2)!=0))
    {
        return false;
    }
    if(hhmac_sha1_finish(&context)!=0)
    {
        return false;
    }
    memcpy(output,context.hash_result,20);
    return true;
}

static bool htls_hmac_md5(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t length1,const uint8_t *data2,size_t length2,uint8_t *output)
{
    hhmac_md5_context_t context;
    if(hhmac_md5_starts(&context,key,key_length)!=0)
    {
        return false;
    }
    if((length1 > 0) && (hhmac_md5_update(&context,data1,length1)!=0))
    {
        return false;
    }
    if((length2 > 0) && (hhmac_md5_update(&context,data2,length2)!=0))
    {
        return false;
    }
    if(hhmac_md5_finish(&context)!=0)
    {
        return false;
    }
    memcpy(output,context.hash_result,16);
    return true;
}

static bool htls_hmac_sha256(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t length1,const uint8_t *data2,size_t length2,uint8_t *output)
{
    hhmac_sha2_sha256_context_t context;
    if(hhmac_sha2_sha256_starts(&context,key,key_length)!=0)
    {
        return false;
    }
    if((length1 > 0) && (hhmac_sha2_sha256_update(&context,data1,length1)!=0))
    {
        return false;
    }
    if((length2 > 0) && (hhmac_sha2_sha256_update(&context,data2,length2)!=0))
    {
        return false;
    }
    if(hhmac_sha2_sha256_finish(&context)!=0)
    {
        return false;
    }
    memcpy(output,context.hash_result,32);
    return true;
}

static bool htls_hmac_sha384(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t length1,const uint8_t *data2,size_t length2,uint8_t *output)
{
    hhmac_sha2_sha384_context_t context;
    if(hhmac_sha2_sha384_starts(&context,key,key_length)!=0)
    {
        return false;
    }
    if((length1 > 0) && (hhmac_sha2_sha384_update(&context,data1,length1)!=0))
    {
        return false;
    }
    if((length2 > 0) && (hhmac_sha2_sha384_update(&context,data2,length2)!=0))
    {
        return false;
    }
    if(hhmac_sha2_sha384_finish(&context)!=0)
    {
        return false;
    }
    memcpy(output,context.hash_result,48);
    return true;
}

static bool htls_hmac_sm3(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t length1,const uint8_t *data2,size_t length2,uint8_t *output)
{
    hhmac_sm3_context_t context;
    if(hhmac_sm3_starts(&context,key,key_length)!=0)
    {
        return false;
    }
    if((length1 > 0) && (hhmac_sm3_update(&context,data1,length1)!=0))
    {
        return false;
    }
    if((length2 > 0) && (hhmac_sm3_update(&context,data2,length2)!=0))
    {
        return false;
    }
    if(hhmac_sm3_finish(&context)!=0)
    {
        return false;
    }
    memcpy(output,context.hash_result,32);
    return true;
}

static bool htls_hmac_gost(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t length1,const uint8_t *data2,size_t length2,uint8_t *output)
{
    hhmac_gost3411_2012_256_context_t context;
    if(hhmac_gost3411_2012_256_starts(&context,key,key_length)!=0)
    {
        return false;
    }
    if((length1 > 0) && (hhmac_gost3411_2012_256_update(&context,data1,length1)!=0))
    {
        return false;
    }
    if((length2 > 0) && (hhmac_gost3411_2012_256_update(&context,data2,length2)!=0))
    {
        return false;
    }
    if(hhmac_gost3411_2012_256_finish(&context)!=0)
    {
        return false;
    }
    memcpy(output,context.hash_result,32);
    htls_secure_zero(&context,sizeof(context));
    return true;
}

static size_t htls_hash_length(uint8_t prf_hash)
{
    return (prf_hash==HTLS_PRF_SHA384)?48:32;
}

static bool htls_hmac_by_hash(uint8_t prf_hash,const uint8_t *key,size_t key_length,const uint8_t *data1,size_t length1,const uint8_t *data2,size_t length2,uint8_t *output)
{
    if(prf_hash==HTLS_PRF_SHA384)
    {
        return htls_hmac_sha384(key,key_length,data1,length1,data2,length2,output);
    }
    if(prf_hash==HTLS_PRF_SM3)
    {
        return htls_hmac_sm3(key,key_length,data1,length1,data2,length2,output);
    }
    if(prf_hash==HTLS_PRF_GOST)
    {
        return htls_hmac_gost(key,key_length,data1,length1,data2,length2,output);
    }
    return htls_hmac_sha256(key,key_length,data1,length1,data2,length2,output);
}

static bool htls_mac_compute(const htls_context_t *context,const uint8_t *key,size_t key_length,uint64_t sequence,uint8_t type,uint16_t version,const uint8_t *fragment,size_t fragment_length,uint8_t *output)
{
    uint8_t header[13];
    header[0]=(uint8_t)(sequence>>56);
    header[1]=(uint8_t)(sequence>>48);
    header[2]=(uint8_t)(sequence>>40);
    header[3]=(uint8_t)(sequence>>32);
    header[4]=(uint8_t)(sequence>>24);
    header[5]=(uint8_t)(sequence>>16);
    header[6]=(uint8_t)(sequence>>8);
    header[7]=(uint8_t)(sequence);
    header[8]=type;
    header[9]=(uint8_t)(version>>8);
    header[10]=(uint8_t)version;
    header[11]=(uint8_t)(fragment_length>>8);
    header[12]=(uint8_t)fragment_length;
    switch(context->mac_hash)
    {
    case HTLS_MAC_MD5:
        return htls_hmac_md5(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    case HTLS_MAC_SHA1:
        return htls_hmac_sha1(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    case HTLS_MAC_SHA256:
        return htls_hmac_sha256(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    case HTLS_MAC_SHA384:
        return htls_hmac_sha384(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    case HTLS_MAC_SM3:
        return htls_hmac_sm3(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    case HTLS_MAC_GOST:
        return htls_hmac_gost(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    default:
        break;
    }
    return false;
}

static bool htls_p_hash_md5(const uint8_t *secret,size_t secret_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length)
{
    uint8_t a[16];
    uint8_t block[16];
    if(!htls_hmac_md5(secret,secret_length,seed,seed_length,NULL,0,a))
    {
        return false;
    }
    size_t offset=0;
    while(offset<output_length)
    {
        if(!htls_hmac_md5(secret,secret_length,a,sizeof(a),seed,seed_length,block))
        {
            return false;
        }
        size_t copy_length=output_length-offset;
        if(copy_length>sizeof(block))
        {
            copy_length=sizeof(block);
        }
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
        if(offset<output_length)
        {
            uint8_t next[16];
            if(!htls_hmac_md5(secret,secret_length,a,sizeof(a),NULL,0,next))
            {
                return false;
            }
            memcpy(a,next,sizeof(a));
        }
    }
    return true;
}

static bool htls_p_hash_sha1(const uint8_t *secret,size_t secret_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length)
{
    uint8_t a[20];
    uint8_t block[20];
    if(!htls_hmac_sha1(secret,secret_length,seed,seed_length,NULL,0,a))
    {
        return false;
    }
    size_t offset=0;
    while(offset<output_length)
    {
        if(!htls_hmac_sha1(secret,secret_length,a,sizeof(a),seed,seed_length,block))
        {
            return false;
        }
        size_t copy_length=output_length-offset;
        if(copy_length>sizeof(block))
        {
            copy_length=sizeof(block);
        }
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
        if(offset<output_length)
        {
            uint8_t next[20];
            if(!htls_hmac_sha1(secret,secret_length,a,sizeof(a),NULL,0,next))
            {
                return false;
            }
            memcpy(a,next,sizeof(a));
        }
    }
    return true;
}

static bool htls_prf_tls10(const uint8_t *secret,size_t secret_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length)
{
    size_t half=(secret_length+1)/2;
    if((secret==NULL) || (half>secret_length))
    {
        return false;
    }
    const uint8_t *s1=secret;
    const uint8_t *s2=secret+(secret_length-half);
    uint8_t md5_output[256];
    uint8_t sha1_output[256];
    if(output_length>sizeof(md5_output))
    {
        return false;
    }
    if(!htls_p_hash_md5(s1,half,seed,seed_length,md5_output,output_length))
    {
        return false;
    }
    if(!htls_p_hash_sha1(s2,half,seed,seed_length,sha1_output,output_length))
    {
        htls_secure_zero(md5_output,sizeof(md5_output));
        return false;
    }
    for(size_t i=0; i<output_length; i++)
    {
        output[i]=(uint8_t)(md5_output[i]^sha1_output[i]);
    }
    htls_secure_zero(md5_output,sizeof(md5_output));
    htls_secure_zero(sha1_output,sizeof(sha1_output));
    return true;
}

static bool htls_prf(uint8_t prf_hash,const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *seed1,size_t seed1_length,const uint8_t *seed2,size_t seed2_length,uint8_t *output,size_t output_length)
{
    uint8_t label_seed[128];
    size_t label_length=strlen(label);
    if((label_length+seed1_length+seed2_length) > sizeof(label_seed))
    {
        return false;
    }
    memcpy(label_seed,label,label_length);
    if(seed1_length > 0)
    {
        memcpy(label_seed+label_length,seed1,seed1_length);
    }
    if(seed2_length > 0)
    {
        memcpy(label_seed+label_length+seed1_length,seed2,seed2_length);
    }
    size_t label_seed_length=label_length+seed1_length+seed2_length;
    if(prf_hash==HTLS_PRF_TLS10)
    {
        bool legacy_ok=htls_prf_tls10(secret,secret_length,label_seed,label_seed_length,output,output_length);
        htls_secure_zero(label_seed,sizeof(label_seed));
        return legacy_ok;
    }
    size_t hash_length=htls_hash_length(prf_hash);

    uint8_t a[HTLS_MAX_HASH_LENGTH];
    uint8_t block[HTLS_MAX_HASH_LENGTH];
    if(!htls_hmac_by_hash(prf_hash,secret,secret_length,label_seed,label_seed_length,NULL,0,a))
    {
        return false;
    }
    size_t offset=0;
    while(offset < output_length)
    {
        if(!htls_hmac_by_hash(prf_hash,secret,secret_length,a,hash_length,label_seed,label_seed_length,block))
        {
            return false;
        }
        size_t copy_length=output_length-offset;
        if(copy_length > hash_length)
        {
            copy_length=hash_length;
        }
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
        if(offset < output_length)
        {
            uint8_t next[HTLS_MAX_HASH_LENGTH];
            if(!htls_hmac_by_hash(prf_hash,secret,secret_length,a,hash_length,NULL,0,next))
            {
                return false;
            }
            memcpy(a,next,hash_length);
        }
    }
    return true;
}

static bool htls_transcript_update(htls_context_t *context,const uint8_t *data,size_t length)
{
    if(hsha2_sha256_update(&context->transcript_sha256,data,length)!=0)
    {
        return false;
    }
    if(hsha2_sha384_update(&context->transcript_sha384,data,length)!=0)
    {
        return false;
    }
    if(hsha2_sha512_update(&context->transcript_sha512,data,length)!=0)
    {
        return false;
    }
    if(hmd5_update(&context->transcript_md5,data,length)!=0)
    {
        return false;
    }
    if(hsha1_update(&context->transcript_sha1,data,length)!=0)
    {
        return false;
    }
    if(hsm3_update(&context->transcript_sm3,data,length)!=0)
    {
        return false;
    }
    if(hstreebog256_update(&context->transcript_gost,data,length)!=0)
    {
        return false;
    }
    if(context->transcript_buffer!=NULL)
    {
        if((length <= (context->transcript_capacity-context->transcript_length)))
        {
            memcpy(context->transcript_buffer+context->transcript_length,data,length);
            context->transcript_length+=length;
        }
        else
        {
            context->flags.transcript_overflow=true;
        }
    }
    return true;
}

static bool htls_transcript_hash(const htls_context_t *context,uint8_t *output,size_t *output_length)
{
    if(context->prf_hash==HTLS_PRF_GOST)
    {
        hstreebog256_context_t copy=context->transcript_gost;
        hstreebog256_hash_t hash;
        if(hstreebog256_finish(&copy,hash)!=0)
        {
            return false;
        }
        memcpy(output,hash,sizeof(hash));
        *output_length=sizeof(hash);
        return true;
    }
    if(context->prf_hash==HTLS_PRF_SM3)
    {
        hsm3_context_t copy=context->transcript_sm3;
        hsm3_sm3_t hash;
        if(hsm3_finish(&copy,hash)!=0)
        {
            return false;
        }
        memcpy(output,hash,sizeof(hash));
        *output_length=sizeof(hash);
        return true;
    }
    if(context->prf_hash==HTLS_PRF_SHA384)
    {
        hsha2_sha384_context_t copy=context->transcript_sha384;
        hsha2_sha384_t hash;
        if(hsha2_sha384_finish(&copy,hash)!=0)
        {
            return false;
        }
        memcpy(output,hash,sizeof(hash));
        *output_length=sizeof(hash);
        return true;
    }
    hsha2_sha256_context_t copy=context->transcript_sha256;
    hsha2_sha256_t hash;
    if(hsha2_sha256_finish(&copy,hash)!=0)
    {
        return false;
    }
    memcpy(output,hash,sizeof(hash));
    *output_length=sizeof(hash);
    return true;
}

static bool htls_transcript_reset(htls_context_t *context)
{
    if((hsha2_sha256_starts(&context->transcript_sha256)!=0)
            || (hsha2_sha384_starts(&context->transcript_sha384)!=0)
            || (hsha2_sha512_starts(&context->transcript_sha512)!=0)
            || (hmd5_starts(&context->transcript_md5)!=0)
            || (hsha1_starts(&context->transcript_sha1)!=0)
            || (hsm3_starts(&context->transcript_sm3)!=0)
            || (hstreebog256_starts(&context->transcript_gost)!=0))
    {
        return false;
    }
    context->transcript_length=0;
    context->flags.transcript_overflow=false;
    return true;
}

static bool htls_tls13_pha_prepare(htls_context_t *context)
{
    /*
     * PHA transcript必须从当前transcript继续。重复PHA时，
     * 当前transcript已包含此前所有PHA消息，不能回滚到首次PHA前。
     */
    return (context!=NULL) && (context->tls13_state!=NULL);
}

static bool htls_transcript_message_hash(htls_context_t *context)
{
    uint8_t hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=0;
    if(!htls_transcript_hash(context,hash,&hash_length))
    {
        return false;
    }
    uint8_t message[4+HTLS_MAX_HASH_LENGTH];
    message[0]=254;
    message[1]=(uint8_t)(hash_length>>16);
    message[2]=(uint8_t)(hash_length>>8);
    message[3]=(uint8_t)hash_length;
    memcpy(message+4,hash,hash_length);
    if(!htls_transcript_reset(context))
    {
        return false;
    }
    return htls_transcript_update(context,message,4+hash_length);
}

static bool htls_transcript_hash_sha256(const htls_context_t *context,uint8_t output[32])
{
    hsha2_sha256_context_t copy=context->transcript_sha256;
    hsha2_sha256_t hash;
    if(hsha2_sha256_finish(&copy,hash)!=0)
    {
        return false;
    }
    memcpy(output,hash,sizeof(hash));
    return true;
}

static bool htls_transcript_hash_sha384(const htls_context_t *context,uint8_t output[48])
{
    hsha2_sha384_context_t copy=context->transcript_sha384;
    hsha2_sha384_t hash;
    if(hsha2_sha384_finish(&copy,hash)!=0)
    {
        return false;
    }
    memcpy(output,hash,sizeof(hash));
    return true;
}

static bool htls_transcript_hash_sha512(const htls_context_t *context,uint8_t output[64])
{
    hsha2_sha512_context_t copy=context->transcript_sha512;
    hsha2_sha512_t hash;
    if(hsha2_sha512_finish(&copy,hash)!=0)
    {
        return false;
    }
    memcpy(output,hash,sizeof(hash));
    return true;
}

static bool htls_transcript_hash_md5_sha1(const htls_context_t *context,uint8_t output[36])
{
    hmd5_context_t md5_copy=context->transcript_md5;
    hsha1_context_t sha1_copy=context->transcript_sha1;
    hmd5_md5_t md5_hash;
    hsha1_sha_t sha1_hash;
    if((hmd5_finish(&md5_copy,md5_hash)!=0) || (hsha1_finish(&sha1_copy,sha1_hash)!=0))
    {
        return false;
    }
    memcpy(output,md5_hash,16);
    memcpy(output+16,sha1_hash,20);
    return true;
}

static bool htls_transcript_hash_sha1(const htls_context_t *context,uint8_t output[20])
{
    hsha1_context_t sha1_copy=context->transcript_sha1;
    hsha1_sha_t sha1_hash;
    if(hsha1_finish(&sha1_copy,sha1_hash)!=0)
    {
        return false;
    }
    memcpy(output,sha1_hash,20);
    return true;
}

static const htls_cipher_suite_info_t *htls_cipher_suite_info_get(uint16_t suite);
static bool htls_dh_setup(htls_context_t *context,uint16_t group);
bool htls_dh_peer_public_valid(const uint8_t *peer,size_t peer_length,const uint8_t *prime,size_t prime_length);

static bool htls_tls13_cipher_suite_supported(uint16_t suite)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    return (info!=NULL) && info->flags.tls13;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_tls13_default_cipher_suite(uint16_t suite,bool dtls13)
{
    const uint16_t *suites=dtls13?htls_dtls13_default_cipher_suites:htls_tls13_default_cipher_suites;
    size_t count=dtls13
                 ?(sizeof(htls_dtls13_default_cipher_suites)/sizeof(htls_dtls13_default_cipher_suites[0]))
                 :(sizeof(htls_tls13_default_cipher_suites)/sizeof(htls_tls13_default_cipher_suites[0]));
    for(size_t i=0; i<count; i++)
    {
        if(suites[i]==suite)
        {
            return true;
        }
    }
    return false;
}

bool htls_internal_test_cipher_suite_info(uint16_t suite,uint8_t *prf_hash,uint8_t *mac_hash)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if(info==NULL)
    {
        return false;
    }
    if(prf_hash!=NULL)
    {
        *prf_hash=info->prf_hash;
    }
    if(mac_hash!=NULL)
    {
        *mac_hash=info->mac_hash;
    }
    return true;
}

bool htls_internal_test_tls13_cipher_suite(uint16_t suite)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    return (info!=NULL) && info->flags.tls13;
}

bool htls_internal_test_cipher_suite_parameters(uint16_t suite,uint8_t *prf_hash,uint8_t *mac_hash,uint8_t *mac_key_length,uint8_t *enc_key_length,uint8_t *fixed_iv_length,uint8_t *tag_length,uint8_t *protection)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if(info==NULL)
    {
        return false;
    }
    if(prf_hash!=NULL)
    {
        *prf_hash=info->prf_hash;
    }
    if(mac_hash!=NULL)
    {
        *mac_hash=info->mac_hash;
    }
    if(mac_key_length!=NULL)
    {
        *mac_key_length=info->mac_key_length;
    }
    if(enc_key_length!=NULL)
    {
        *enc_key_length=info->enc_key_length;
    }
    if(fixed_iv_length!=NULL)
    {
        *fixed_iv_length=info->fixed_iv_length;
    }
    if(tag_length!=NULL)
    {
        *tag_length=info->tag_length;
    }
    if(protection!=NULL)
    {
        *protection=info->htls_tls_protection;
    }
    return true;
}

uint8_t htls_internal_test_cipher_suite_key_exchange(uint16_t suite)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    return (info!=NULL)?info->key_exchange:0xFF;
}

static bool htls_test_suite_list_contains(const uint16_t *suites,size_t count,uint16_t suite)
{
    for(size_t i=0; i<count; i++)
    {
        if(suites[i]==suite)
        {
            return true;
        }
    }
    return false;
}

bool htls_internal_test_tls12_default_cipher_suite(uint16_t suite)
{
    return htls_test_suite_list_contains(htls_default_cipher_suites,
                                         sizeof(htls_default_cipher_suites)/sizeof(htls_default_cipher_suites[0]),suite);
}

bool htls_internal_test_tls12_psk_cipher_suite(uint16_t suite)
{
    return htls_test_suite_list_contains(htls_psk_cipher_suites,
                                         sizeof(htls_psk_cipher_suites)/sizeof(htls_psk_cipher_suites[0]),suite);
}
#endif

static bool htls_tls13_cipher_suite_setup(htls_context_t *context,uint16_t suite)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if((context==NULL) || (info==NULL) || !info->flags.tls13)
    {
        return false;
    }
    context->cipher_suite=suite;
    context->suite_info=info;
    context->prf_hash=info->prf_hash;
    context->enc_key_length=info->enc_key_length;
    context->fixed_iv_length=info->fixed_iv_length;
    context->tag_length=info->tag_length;
    context->mac_key_length=0;
    context->mac_hash=HTLS_MAC_NONE;
    context->tls13_hash_length=htls_hash_length(info->prf_hash);
    context->tls13_key_length=info->enc_key_length;
    return true;
}

static bool htls_hkdf_extract(uint8_t prf_hash,const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,uint8_t *output)
{
    uint8_t zero_salt[HTLS_MAX_HASH_LENGTH];
    if(salt==NULL)
    {
        memset(zero_salt,0,htls_hash_length(prf_hash));
        salt=zero_salt;
        salt_length=htls_hash_length(prf_hash);
    }
    return htls_hmac_by_hash(prf_hash,salt,salt_length,ikm,ikm_length,NULL,0,output);
}

static bool htls_hkdf_expand(uint8_t prf_hash,const uint8_t *prk,size_t prk_length,const uint8_t *info,size_t info_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=htls_hash_length(prf_hash);
    uint8_t previous[HTLS_MAX_HASH_LENGTH];
    size_t previous_length=0;
    size_t offset=0;
    uint8_t counter=1;
    while(offset<output_length)
    {
        uint8_t input[HTLS_MAX_HASH_LENGTH+512+1];
        if((info_length+previous_length+1)>sizeof(input))
        {
            return false;
        }
        memcpy(input,previous,previous_length);
        memcpy(input+previous_length,info,info_length);
        input[previous_length+info_length]=counter;
        uint8_t block[HTLS_MAX_HASH_LENGTH];
        if(!htls_hmac_by_hash(prf_hash,prk,prk_length,input,previous_length+info_length+1,NULL,0,block))
        {
            return false;
        }
        memcpy(previous,block,hash_length);
        previous_length=hash_length;
        size_t copy_length=output_length-offset;
        if(copy_length>hash_length)
        {
            copy_length=hash_length;
        }
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
        counter++;
    }
    return true;
}

static bool htls_hkdf_expand_label(bool dtls13,uint8_t prf_hash,const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *context_data,size_t context_length,uint8_t *output,size_t output_length)
{
    const char *prefix=dtls13?"dtls13":"tls13 ";
    size_t prefix_length=strlen(prefix);
    size_t label_length=strlen(label);
    if((label_length>255) || ((prefix_length+label_length)>255))
    {
        return false;
    }
    if((context_length>255) || (output_length>0xFFFF))
    {
        return false;
    }
    uint8_t info[2+1+6+255+1+255];
    size_t offset=0;
    info[offset++]=(uint8_t)(output_length>>8);
    info[offset++]=(uint8_t)output_length;
    info[offset++]=(uint8_t)(prefix_length+label_length);
    memcpy(info+offset,prefix,prefix_length);
    offset+=prefix_length;
    memcpy(info+offset,label,label_length);
    offset+=label_length;
    info[offset++]=(uint8_t)context_length;
    if(context_length>0)
    {
        memcpy(info+offset,context_data,context_length);
        offset+=context_length;
    }
    return htls_hkdf_expand(prf_hash,secret,secret_length,info,offset,output,output_length);
}

static bool htls_tls13_derive_secret(bool dtls13,uint8_t prf_hash,const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *transcript_hash,size_t transcript_hash_length,uint8_t *output)
{
    return htls_hkdf_expand_label(dtls13,prf_hash,secret,secret_length,label,transcript_hash,transcript_hash_length,output,htls_hash_length(prf_hash));
}

static bool htls_tls13_derive_secret_empty(bool dtls13,uint8_t prf_hash,const uint8_t *secret,size_t secret_length,const char *label,uint8_t *output)
{
    static const uint8_t empty[1]={0};
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=htls_hash_length(prf_hash);
    if(prf_hash==HTLS_PRF_GOST)
    {
        (void)hstreebog256(empty,0,transcript_hash);
    }
    else if(prf_hash==HTLS_PRF_SHA384)
    {
        (void)hsha2_sha384(empty,0,transcript_hash);
    }
    else if(prf_hash==HTLS_PRF_SM3)
    {
        (void)hsm3_sm3(empty,0,transcript_hash);
    }
    else
    {
        (void)hsha2_sha256(empty,0,transcript_hash);
    }
    return htls_tls13_derive_secret(dtls13,prf_hash,secret,secret_length,label,transcript_hash,hash_length,output);
}

static bool htls_tls13_install_traffic_keys(htls_context_t *context,bool write,const uint8_t *secret,size_t secret_length)
{
    size_t hash_length=htls_hash_length(context->prf_hash);
    size_t iv_length=context->fixed_iv_length;
    uint8_t key[HTLS_MAX_KEY];
    uint8_t iv[HTLS_MAX_HASH_LENGTH];
    uint8_t sn_key[HTLS_MAX_KEY];
    if((iv_length==0) || (iv_length>sizeof(iv))
            || (context->tls13_key_length>sizeof(key)))
    {
        return false;
    }
    if(!htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,secret_length,"key",NULL,0,key,context->tls13_key_length))
    {
        return false;
    }
    if(!htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,secret_length,"iv",NULL,0,iv,iv_length)
            || !htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,secret_length,"sn",NULL,0,sn_key,context->tls13_key_length))
    {
        htls_secure_zero(key,sizeof(key));
        return false;
    }
    if(context->suite_info!=NULL && context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        if(write)
        {
            (void)haes_gcm_set_key(&context->htls_tls_protection.gcm.htls_tls_write,key,(int)(context->tls13_key_length*8));
        }
        else
        {
            (void)haes_gcm_set_key(&context->htls_tls_protection.gcm.htls_tls_read,key,(int)(context->tls13_key_length*8));
        }
    }
    else if(context->suite_info!=NULL && context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        if(write)
        {
            (void)hccm_set_key(&context->htls_tls_protection.ccm.htls_tls_write,key,(int)(context->tls13_key_length*8),context->tag_length);
        }
        else
        {
            (void)hccm_set_key(&context->htls_tls_protection.ccm.htls_tls_read,key,(int)(context->tls13_key_length*8),context->tag_length);
        }
    }
    else if(context->suite_info!=NULL && context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        if(write)
        {
            (void)hsm4_gcm_set_key(&context->htls_tls_protection.sm4_gcm.htls_tls_write,key);
        }
        else
        {
            (void)hsm4_gcm_set_key(&context->htls_tls_protection.sm4_gcm.htls_tls_read,key);
        }
    }
    else if(context->suite_info!=NULL && context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        if(write)
        {
            (void)hsm4_ccm_set_key(&context->htls_tls_protection.sm4_ccm.htls_tls_write,key,context->tag_length);
        }
        else
        {
            (void)hsm4_ccm_set_key(&context->htls_tls_protection.sm4_ccm.htls_tls_read,key,context->tag_length);
        }
    }
    if(write)
    {
        memcpy(context->write_enc_key,key,context->tls13_key_length);
        memcpy(context->write_iv,iv,iv_length);
        memcpy(context->tls13_state->write_sn_key,sn_key,context->tls13_key_length);
    }
    else
    {
        memcpy(context->read_enc_key,key,context->tls13_key_length);
        memcpy(context->read_iv,iv,iv_length);
        memcpy(context->tls13_state->read_sn_key,sn_key,context->tls13_key_length);
    }
    htls_secure_zero(key,sizeof(key));
    htls_secure_zero(sn_key,sizeof(sn_key));
    htls_secure_zero(iv,sizeof(iv));
    (void)hash_length;
    return true;
}

static bool htls_tls13_derive_handshake_secrets(htls_context_t *context,const uint8_t *shared_secret,size_t shared_length)
{
    uint8_t zeros[HTLS_MAX_HASH_LENGTH];
    uint8_t early_secret[HTLS_MAX_HASH_LENGTH];
    uint8_t derived[HTLS_MAX_HASH_LENGTH];
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=htls_hash_length(context->prf_hash);
    memset(zeros,0,sizeof(zeros));
    if((shared_secret==NULL) || (shared_length==0))
    {
        /* psk_ke: RFC8446使用hash_length个0作为(EC)DHE输入。 */
        shared_secret=zeros;
        shared_length=hash_length;
    }
    const uint8_t *psk_ikm=zeros;
    size_t psk_ikm_length=hash_length;
    if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL) && (context->tls13_psk_length>0))
    {
        psk_ikm=context->tls13_psk;
        psk_ikm_length=context->tls13_psk_length;
    }
    if(!htls_hkdf_extract(context->prf_hash,zeros,hash_length,psk_ikm,psk_ikm_length,early_secret))
    {
        return false;
    }
    if(!htls_tls13_derive_secret_empty(context->flags.dtls13,context->prf_hash,early_secret,hash_length,"derived",derived))
    {
        return false;
    }
    if(!htls_hkdf_extract(context->prf_hash,derived,hash_length,shared_secret,shared_length,context->tls13_handshake_secret))
    {
        return false;
    }
    if(!htls_transcript_hash(context,transcript_hash,&hash_length))
    {
        return false;
    }
    if(!htls_tls13_derive_secret(context->flags.dtls13,context->prf_hash,context->tls13_handshake_secret,hash_length,
                                 "c hs traffic",transcript_hash,hash_length,context->tls13_client_hs_secret))
    {
        return false;
    }
    if(!htls_tls13_derive_secret(context->flags.dtls13,context->prf_hash,context->tls13_handshake_secret,hash_length,
                                 "s hs traffic",transcript_hash,hash_length,context->tls13_server_hs_secret))
    {
        return false;
    }
    htls_keylog(context,"CLIENT_HANDSHAKE_TRAFFIC_SECRET",context->tls13_client_hs_secret,hash_length);
    htls_keylog(context,"SERVER_HANDSHAKE_TRAFFIC_SECRET",context->tls13_server_hs_secret,hash_length);
    if(!htls_tls13_derive_secret_empty(context->flags.dtls13,context->prf_hash,context->tls13_handshake_secret,hash_length,"derived",derived))
    {
        return false;
    }
    if(!htls_hkdf_extract(context->prf_hash,derived,hash_length,zeros,hash_length,context->tls13_master_secret))
    {
        return false;
    }
    if(!htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,context->tls13_client_hs_secret,hash_length,
                               "finished",NULL,0,context->tls13_client_finished_key,hash_length))
    {
        return false;
    }
    if(!htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,context->tls13_server_hs_secret,hash_length,
                               "finished",NULL,0,context->tls13_server_finished_key,hash_length))
    {
        return false;
    }
    htls_secure_zero(early_secret,sizeof(early_secret));
    htls_secure_zero(derived,sizeof(derived));
    if(context->tls13_state!=NULL)
    {
        context->tls13_state->secret_flags.handshake_ready=true;
    }
    return true;
}

static bool htls_tls13_derive_early_keys(htls_context_t *context)
{
    if((context->tls13_state==NULL) || (context->tls13_state->psk_state==NULL)
            || !context->flags.tls13_early_data_offered || !context->flags.tls13_psk_offered
            || (context->tls13_psk_length==0))
    {
        return false;
    }
    uint16_t suite=(context->tls13_resume_cipher_suite!=0)?context->tls13_resume_cipher_suite:context->cipher_suite;
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if((info==NULL) || !info->flags.tls13 || (info->enc_key_length==0))
    {
        return false;
    }
    size_t hash_length=htls_hash_length(info->prf_hash);
    if((hash_length==0) || (hash_length!=context->tls13_psk_length))
    {
        return false;
    }
    context->prf_hash=info->prf_hash;
    context->tls13_hash_length=hash_length;
    context->tls13_key_length=info->enc_key_length;
    uint8_t zeros[HTLS_MAX_HASH_LENGTH];
    uint8_t early_secret[HTLS_MAX_HASH_LENGTH];
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t transcript_hash_length=0;
    memset(zeros,0,sizeof(zeros));
    if(!htls_hkdf_extract(info->prf_hash,zeros,hash_length,context->tls13_psk,context->tls13_psk_length,early_secret)
            || !htls_transcript_hash(context,transcript_hash,&transcript_hash_length))
    {
        htls_secure_zero(early_secret,sizeof(early_secret));
        return false;
    }
    uint8_t secret[HTLS_MAX_HASH_LENGTH];
    if(!htls_tls13_derive_secret(context->flags.dtls13,info->prf_hash,early_secret,hash_length,"c e traffic",transcript_hash,transcript_hash_length,secret))
    {
        htls_secure_zero(early_secret,sizeof(early_secret));
        return false;
    }
    uint8_t key[HTLS_MAX_KEY];
    uint8_t iv[HTLS_MAX_HASH_LENGTH];
    uint8_t sn_key[HTLS_MAX_KEY];
    size_t iv_length=info->fixed_iv_length;
    if((iv_length==0) || (iv_length>sizeof(iv)))
    {
        htls_secure_zero(early_secret,sizeof(early_secret));
        htls_secure_zero(secret,sizeof(secret));
        return false;
    }
    if(!htls_hkdf_expand_label(context->flags.dtls13,info->prf_hash,secret,hash_length,"key",NULL,0,key,info->enc_key_length)
            || !htls_hkdf_expand_label(context->flags.dtls13,info->prf_hash,secret,hash_length,"iv",NULL,0,iv,iv_length)
            || !htls_hkdf_expand_label(context->flags.dtls13,info->prf_hash,secret,hash_length,"sn",NULL,0,sn_key,info->enc_key_length))
    {
        htls_secure_zero(early_secret,sizeof(early_secret));
        htls_secure_zero(secret,sizeof(secret));
        htls_secure_zero(key,sizeof(key));
        htls_secure_zero(sn_key,sizeof(sn_key));
        return false;
    }
    context->suite_info=info;
    context->tag_length=info->tag_length;
    context->enc_key_length=info->enc_key_length;
    context->fixed_iv_length=info->fixed_iv_length;
    memcpy(context->tls13_state->early_secret,early_secret,hash_length);
    memcpy(context->tls13_state->early_traffic_secret,secret,hash_length);
    memcpy(context->tls13_state->early_key,key,info->enc_key_length);
    memcpy(context->tls13_state->early_sn_key,sn_key,info->enc_key_length);
    memcpy(context->tls13_state->early_write_iv,iv,iv_length);
    memcpy(context->tls13_state->early_read_iv,iv,iv_length);
    context->tls13_state->early_key_length=info->enc_key_length;
    context->tls13_state->early_write_sequence=0;
    context->tls13_state->early_read_sequence=0;
    memset(&context->tls13_state->early_protection,0,sizeof(context->tls13_state->early_protection));
    if(info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        (void)haes_gcm_set_key(&context->tls13_state->early_protection.gcm.htls_tls_read,key,(int)(info->enc_key_length*8));
        (void)haes_gcm_set_key(&context->tls13_state->early_protection.gcm.htls_tls_write,key,(int)(info->enc_key_length*8));
    }
    else if(info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        (void)hccm_set_key(&context->tls13_state->early_protection.ccm.htls_tls_read,key,(int)(info->enc_key_length*8),info->tag_length);
        (void)hccm_set_key(&context->tls13_state->early_protection.ccm.htls_tls_write,key,(int)(info->enc_key_length*8),info->tag_length);
    }
    else if(info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        (void)hsm4_gcm_set_key(&context->tls13_state->early_protection.sm4_gcm.htls_tls_read,key);
        (void)hsm4_gcm_set_key(&context->tls13_state->early_protection.sm4_gcm.htls_tls_write,key);
    }
    else if(info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        (void)hsm4_ccm_set_key(&context->tls13_state->early_protection.sm4_ccm.htls_tls_read,key,info->tag_length);
        (void)hsm4_ccm_set_key(&context->tls13_state->early_protection.sm4_ccm.htls_tls_write,key,info->tag_length);
    }
    else if((info->htls_tls_protection!=HTLS_PROTECTION_CHACHA20_POLY1305)
            && (info->htls_tls_protection!=HTLS_PROTECTION_INTEGRITY_ONLY)
            && (info->htls_tls_protection!=HTLS_PROTECTION_GOST_MGM_L)
            && (info->htls_tls_protection!=HTLS_PROTECTION_GOST_MGM_S))
    {
        /* 未知保护方式：不设置initialized，保持0-RTT fail-closed。 */
        htls_secure_zero(context->tls13_state->early_secret,sizeof(context->tls13_state->early_secret));
        htls_secure_zero(context->tls13_state->early_traffic_secret,sizeof(context->tls13_state->early_traffic_secret));
        htls_secure_zero(context->tls13_state->early_key,sizeof(context->tls13_state->early_key));
        htls_secure_zero(context->tls13_state->early_sn_key,sizeof(context->tls13_state->early_sn_key));
        htls_secure_zero(context->tls13_state->early_write_iv,sizeof(context->tls13_state->early_write_iv));
        htls_secure_zero(context->tls13_state->early_read_iv,sizeof(context->tls13_state->early_read_iv));
        htls_secure_zero(early_secret,sizeof(early_secret));
        htls_secure_zero(secret,sizeof(secret));
        htls_secure_zero(key,sizeof(key));
        htls_secure_zero(sn_key,sizeof(sn_key));
        return false;
    }
    context->tls13_state->early_flags.initialized=true;
    if(context->flags.dtls13 && (context->dtls_state!=NULL))
    {
        if(context->htls_tls_role==HTLS_ROLE_CLIENT)
        {
            context->dtls_state->dtls13_write_epoch=1;
        }
        else
        {
            context->dtls_state->dtls13_read_epoch=1;
        }
    }
    htls_keylog(context,"CLIENT_EARLY_TRAFFIC_SECRET",secret,hash_length);
    htls_secure_zero(early_secret,sizeof(early_secret));
    htls_secure_zero(secret,sizeof(secret));
    htls_secure_zero(key,sizeof(key));
    htls_secure_zero(sn_key,sizeof(sn_key));
    context->tls13_state->secret_flags.early_ready=true;
    return true;
}

static bool htls_tls13_derive_application_secrets(htls_context_t *context)
{
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=0;
    if(!htls_transcript_hash(context,transcript_hash,&hash_length))
    {
        return false;
    }
    if(!htls_tls13_derive_secret(context->flags.dtls13,context->prf_hash,context->tls13_master_secret,hash_length,
                                 "c ap traffic",transcript_hash,hash_length,context->tls13_client_ap_secret))
    {
        return false;
    }
    if(!htls_tls13_derive_secret(context->flags.dtls13,context->prf_hash,context->tls13_master_secret,hash_length,
                                 "s ap traffic",transcript_hash,hash_length,context->tls13_server_ap_secret))
    {
        return false;
    }
    if(!htls_tls13_derive_secret(context->flags.dtls13,context->prf_hash,context->tls13_master_secret,hash_length,
                                 "exp master",transcript_hash,hash_length,context->tls13_exporter_master_secret))
    {
        return false;
    }
    htls_keylog(context,"CLIENT_TRAFFIC_SECRET_0",context->tls13_client_ap_secret,hash_length);
    htls_keylog(context,"SERVER_TRAFFIC_SECRET_0",context->tls13_server_ap_secret,hash_length);
    htls_keylog(context,"EXPORTER_SECRET",context->tls13_exporter_master_secret,hash_length);
    if(context->tls13_state!=NULL)
    {
        context->tls13_state->secret_flags.application_ready=true;
    }
    return true;
}


static bool htls_tls13_derive_resumption_master_secret(htls_context_t *context)
{
    if((context->tls13_state==NULL) || (context->tls13_state->psk_state==NULL))
    {
        return true;
    }
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=0;
    if(!htls_transcript_hash(context,transcript_hash,&hash_length))
    {
        return false;
    }
    if(!htls_tls13_derive_secret(context->flags.dtls13,context->prf_hash,context->tls13_master_secret,hash_length,
                                 "res master",transcript_hash,hash_length,context->tls13_resumption_secret))
    {
        return false;
    }
    context->tls13_resumption_secret_length=hash_length;
    return true;
}

static bool htls_tls13_derive_psk(bool dtls13,uint8_t prf_hash,const uint8_t *secret,size_t secret_length,const uint8_t *nonce,size_t nonce_length,uint8_t *psk,size_t *psk_length)
{
    size_t hash_length=htls_hash_length(prf_hash);
    if((secret==NULL) || (secret_length==0) || (psk==NULL) || (psk_length==NULL) || (hash_length==0))
    {
        return false;
    }
    if(!htls_hkdf_expand_label(dtls13,prf_hash,secret,secret_length,"resumption",nonce,nonce_length,psk,hash_length))
    {
        return false;
    }
    *psk_length=hash_length;
    return true;
}

static bool htls_tls13_binder_from_hash(bool dtls13,uint8_t prf_hash,const uint8_t *psk,size_t psk_length,const uint8_t *transcript_hash,size_t transcript_hash_length,const char *binder_label,uint8_t *binder)
{
    size_t hash_length=htls_hash_length(prf_hash);
    if((psk==NULL) || (psk_length==0) || (transcript_hash==NULL) || (binder==NULL)
            || (hash_length==0) || (transcript_hash_length!=hash_length))
    {
        return false;
    }
    uint8_t zeros[HTLS_MAX_HASH_LENGTH];
    uint8_t early_secret[HTLS_MAX_HASH_LENGTH];
    uint8_t binder_key[HTLS_MAX_HASH_LENGTH];
    uint8_t finished_key[HTLS_MAX_HASH_LENGTH];
    memset(zeros,0,sizeof(zeros));
    if(!htls_hkdf_extract(prf_hash,zeros,hash_length,psk,psk_length,early_secret)
            || (binder_label==NULL)
            || !htls_tls13_derive_secret_empty(dtls13,prf_hash,early_secret,hash_length,binder_label,binder_key)
            || !htls_hkdf_expand_label(dtls13,prf_hash,binder_key,hash_length,"finished",NULL,0,finished_key,hash_length)
            || !htls_hmac_by_hash(prf_hash,finished_key,hash_length,transcript_hash,transcript_hash_length,NULL,0,binder))
    {
        htls_secure_zero(early_secret,sizeof(early_secret));
        htls_secure_zero(binder_key,sizeof(binder_key));
        htls_secure_zero(finished_key,sizeof(finished_key));
        return false;
    }
    htls_secure_zero(early_secret,sizeof(early_secret));
    htls_secure_zero(binder_key,sizeof(binder_key));
    htls_secure_zero(finished_key,sizeof(finished_key));
    return true;
}

static void htls_dtls13_clear_old_read_keys(htls_context_t *context)
{
    htls_dtls_state_t *state=(context!=NULL)?context->dtls_state:NULL;
    if(state==NULL)
    {
        return;
    }
    htls_secure_zero(state->dtls13_old_read_enc_key,sizeof(state->dtls13_old_read_enc_key));
    htls_secure_zero(state->dtls13_old_read_sn_key,sizeof(state->dtls13_old_read_sn_key));
    htls_secure_zero(state->dtls13_old_read_iv,sizeof(state->dtls13_old_read_iv));
    htls_secure_zero(&state->dtls13_old_read_protection,sizeof(state->dtls13_old_read_protection));
    state->dtls13_old_read_sequence=0;
    state->dtls13_old_replay_highest=0;
    state->dtls13_old_replay_bitmap=0;
    state->flags.dtls13_old_read_valid=false;
}

/*
 * DTLS1.3切换读密钥前保留上一代读密钥与独立抗重放窗口，用于解密对端重传的旧epoch记录。
 */
static void htls_dtls13_snapshot_old_read_keys(htls_context_t *context)
{
    htls_dtls_state_t *state=context->dtls_state;
    size_t key_length=context->tls13_key_length;
    if((state==NULL) || (context->suite_info==NULL) || (context->tls13_state==NULL)
            || (key_length==0) || (key_length>sizeof(state->dtls13_old_read_enc_key)))
    {
        htls_dtls13_clear_old_read_keys(context);
        return;
    }
    htls_dtls13_clear_old_read_keys(context);
    memcpy(state->dtls13_old_read_enc_key,context->read_enc_key,key_length);
    memcpy(state->dtls13_old_read_sn_key,context->tls13_state->read_sn_key,key_length);
    memcpy(state->dtls13_old_read_iv,context->read_iv,sizeof(state->dtls13_old_read_iv));
    if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
    {
        state->dtls13_old_read_protection.gcm.htls_tls_read=context->htls_tls_protection.gcm.htls_tls_read;
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
    {
        state->dtls13_old_read_protection.ccm.htls_tls_read=context->htls_tls_protection.ccm.htls_tls_read;
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
    {
        state->dtls13_old_read_protection.sm4_gcm.htls_tls_read=context->htls_tls_protection.sm4_gcm.htls_tls_read;
    }
    else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)
    {
        state->dtls13_old_read_protection.sm4_ccm.htls_tls_read=context->htls_tls_protection.sm4_ccm.htls_tls_read;
    }
    state->dtls13_old_read_epoch=state->dtls13_read_epoch;
    state->dtls13_old_read_sequence=context->read_sequence;
    if(state->replay_epoch==state->dtls13_old_read_epoch)
    {
        state->dtls13_old_replay_highest=state->replay_highest;
        state->dtls13_old_replay_bitmap=state->replay_bitmap;
    }
    state->flags.dtls13_old_read_valid=true;
}

static bool htls_tls13_update_traffic_secret(htls_context_t *context,bool write)
{
    uint8_t *secret=write?context->tls13_write_traffic_secret:context->tls13_read_traffic_secret;
    uint8_t next[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=context->tls13_hash_length;
    if((hash_length==0) || (hash_length>sizeof(next)))
    {
        return false;
    }
    if(!htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,hash_length,"traffic upd",NULL,0,next,hash_length))
    {
        return false;
    }
    memcpy(secret,next,hash_length);
    if(!write && context->flags.dtls13)
    {
        htls_dtls13_snapshot_old_read_keys(context);
    }
    if(!htls_tls13_install_traffic_keys(context,write,secret,hash_length))
    {
        if(!write && context->flags.dtls13)
        {
            htls_dtls13_clear_old_read_keys(context);
        }
        htls_secure_zero(next,sizeof(next));
        return false;
    }
    if(write)
    {
        context->write_sequence=0;
        context->tls13_write_generation++;
    }
    else
    {
        context->read_sequence=0;
        context->tls13_read_generation++;
    }
    {
        char label[64];
        bool client_secret=write?(context->htls_tls_role==HTLS_ROLE_CLIENT):(context->htls_tls_role==HTLS_ROLE_SERVER);
        snprintf(label,sizeof(label),"%s_TRAFFIC_SECRET_%u",client_secret?"CLIENT":"SERVER",
                 (unsigned)(write?context->tls13_write_generation:context->tls13_read_generation));
        htls_keylog(context,label,secret,hash_length);
    }
    htls_secure_zero(next,sizeof(next));
    return true;
}

static const htls_cipher_suite_info_t *htls_cipher_suite_info_get(uint16_t suite)
{
    for(size_t i=0; i<(sizeof(htls_cipher_suite_infos)/sizeof(htls_cipher_suite_infos[0])); i++)
    {
        if(htls_cipher_suite_infos[i].htls_tls_identifier==suite)
        {
            return &htls_cipher_suite_infos[i];
        }
    }
    return NULL;
}

static bool htls_cipher_suite_supported(uint16_t suite)
{
    return htls_cipher_suite_info_get(suite)!=NULL;
}

static bool htls_cipher_suite_in_list(const uint16_t *suites,size_t count,uint16_t suite)
{
    for(size_t i=0; i<count; i++)
    {
        if(suites[i]==suite)
        {
            return true;
        }
    }
    return false;
}

static bool htls_cipher_suite_allowed(const htls_context_t *context,uint16_t suite)
{
    if(context->flags.quic && !htls_quic_cipher_suite_allowed(suite))
    {
        /* QUIC只允许AES-GCM与ChaCha20-Poly1305，显式配置的CCM/CCM_8/SM4也不协商。 */
        return false;
    }
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if((info!=NULL) && ((info->htls_tls_protection==HTLS_PROTECTION_GOST_CTR_OMAC)
                        || (info->htls_tls_protection==HTLS_PROTECTION_GOST_CNT_IMIT)
                        || (info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_L)
                        || (info->htls_tls_protection==HTLS_PROTECTION_GOST_MGM_S)))
    {
        if(context->flags.dtls || context->flags.dtls13)
        {
            return false;
        }
        if(!info->flags.tls13 && (context->negotiated_version!=0)
                && (context->negotiated_version<HTLS_VERSION_TLS12))
        {
            return false;
        }
        if(info->flags.tls13 && (context->min_version>HTLS_VERSION_TLS13))
        {
            return false;
        }
    }
    if((info!=NULL) && !info->flags.tls13 && (context->negotiated_version!=0)
            && (context->negotiated_version<HTLS_VERSION_TLS12)
            && (info->mac_hash!=HTLS_MAC_SHA1) && (info->mac_hash!=HTLS_MAC_MD5))
    {
        /* TLS1.0/1.1不支持SHA256/SHA384 MAC套件。 */
        return false;
    }
    if((info!=NULL) && htls_key_exchange_is_srp(info->key_exchange))
    {
        /* SRP支持TLS1.2与DTLS1.2，不支持DTLS1.3/QUIC及TLS1.0/1.1。 */
        if(context->flags.quic || context->flags.dtls13)
        {
            return false;
        }
        if((context->negotiated_version!=0) && (context->negotiated_version<HTLS_VERSION_TLS12))
        {
            return false;
        }
        if(context->htls_tls_role==HTLS_ROLE_CLIENT)
        {
            if((context->htls_tls_config.srp_username==NULL)
                    || (context->htls_tls_config.srp_username[0]=='\0')
                    || (context->htls_tls_config.srp_password==NULL))
            {
                return false;
            }
        }
        else if(context->htls_tls_config.srp_verifier_callback==NULL)
        {
            return false;
        }
    }
    if((context->flags.dtls) && (info!=NULL)
            && ((info->htls_tls_protection==HTLS_PROTECTION_CBC)
                || (info->htls_tls_protection==HTLS_PROTECTION_RC4)
                || (info->htls_tls_protection==HTLS_PROTECTION_NULL)))
    {
        /* DTLS1.2仅SRP套件使用CBC记录保护，其余CBC/RC4/NULL套件不协商。 */
        if(!(context->flags.dtls && !context->flags.dtls13 && htls_key_exchange_is_srp(info->key_exchange)))
        {
            return false;
        }
    }
    if((context->flags.dtls13) && (info!=NULL)
            && (info->htls_tls_identifier==HTLS_CIPHER_AES_128_CCM_8_SHA256))
    {
        /* DTLS1.3不使用CCM_8：8字节标签缺少伪造上限。 */
        return false;
    }
    if((context->flags.dtls13) && (info!=NULL)
            && ((info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
                || (info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)))
    {
        /* DTLS1.3不协商SM4-GCM/CCM（SM4仅用于TLS1.3记录层）。 */
        return false;
    }
    if((context->flags.dtls13) && (info!=NULL)
            && (info->htls_tls_protection==HTLS_PROTECTION_INTEGRITY_ONLY))
    {
        /* 仅完整性套件目前只实现TLS1.3记录层，不在DTLS1.3中协商。 */
        return false;
    }
    if((context->htls_tls_config.cipher_suites!=NULL)
            && (context->htls_tls_config.cipher_suite_count>0))
    {
        return htls_cipher_suite_in_list(context->htls_tls_config.cipher_suites,
                                         context->htls_tls_config.cipher_suite_count,suite);
    }
    if(info==NULL)
    {
        return false;
    }
    /*
     * 无显式列表时只使用与协议版本匹配的默认白名单，匿名/NULL套件默认不启用。
     * negotiated_version在ClientHello构造阶段可能还是0，此时按配置版本范围判断。
     */
    bool tls13_possible;
    bool tls12_possible;
    if(context->negotiated_version!=0)
    {
        tls13_possible=(context->negotiated_version>=HTLS_VERSION_TLS13);
        tls12_possible=(context->negotiated_version<HTLS_VERSION_TLS13);
    }
    else
    {
        tls13_possible=context->flags.dtls13 || context->flags.quic || context->flags.tls13
                      || (context->max_version>=HTLS_VERSION_TLS13);
        tls12_possible=(context->min_version<=HTLS_VERSION_TLS12);
    }
    if(info->flags.tls13)
    {
        if(!tls13_possible)
        {
            return false;
        }
        if(context->flags.dtls13)
        {
            return htls_cipher_suite_in_list(htls_dtls13_default_cipher_suites,
                                             sizeof(htls_dtls13_default_cipher_suites)/sizeof(htls_dtls13_default_cipher_suites[0]),suite);
        }
        return htls_cipher_suite_in_list(htls_tls13_default_cipher_suites,
                                         sizeof(htls_tls13_default_cipher_suites)/sizeof(htls_tls13_default_cipher_suites[0]),suite);
    }
    if(!tls12_possible)
    {
        return false;
    }
    if((context->negotiated_version!=0) && (context->negotiated_version<=HTLS_VERSION_TLS11)
            && htls_cipher_suite_in_list(htls_legacy_default_cipher_suites,
                                         sizeof(htls_legacy_default_cipher_suites)/sizeof(htls_legacy_default_cipher_suites[0]),suite))
    {
        /* TLS1.0/1.1协商时默认列表使用CBC-SHA套件。 */
        return true;
    }
    if(htls_cipher_suite_in_list(htls_default_cipher_suites,
                                 sizeof(htls_default_cipher_suites)/sizeof(htls_default_cipher_suites[0]),suite))
    {
        return true;
    }
    if(htls_tls_config_has_psk(&context->htls_tls_config))
    {
        return htls_cipher_suite_in_list(htls_psk_cipher_suites,
                                         sizeof(htls_psk_cipher_suites)/sizeof(htls_psk_cipher_suites[0]),suite);
    }
    return false;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_cipher_suite_allowed(const htls_context_t *context,uint16_t suite)
{
    return htls_cipher_suite_allowed(context,suite);
}
#endif

static bool htls_negotiate_encrypt_then_mac(htls_context_t *context,uint16_t suite,bool peer_supports)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if(info==NULL)
    {
        context->flags.encrypt_then_mac=false;
        return false;
    }
    if(info->htls_tls_protection!=HTLS_PROTECTION_CBC)
    {
        context->flags.encrypt_then_mac=false;
        return true;
    }
#if !HTLS_ENABLE_INSECURE_MTE
    if(peer_supports)
    {
        context->flags.encrypt_then_mac=true;
        return true;
    }
    context->flags.encrypt_then_mac=false;
    return false;
#else
    if(context->htls_tls_config.encrypt_then_mac==HTLS_ETM_DISABLED)
    {
        context->flags.encrypt_then_mac=false;
        return true;
    }
    if(peer_supports)
    {
        context->flags.encrypt_then_mac=true;
        return true;
    }
    context->flags.encrypt_then_mac=false;
    if(context->htls_tls_config.encrypt_then_mac==HTLS_ETM_REQUIRE)
    {
        return false;
    }
    return true;
#endif
}

static uint8_t htls_max_fragment_length_code(size_t size)
{
    switch(size)
    {
    case 512:
        return 1;
    case 1024:
        return 2;
    case 2048:
        return 3;
    case 4096:
        return 4;
    default:
        break;
    }
    return 0;
}

static size_t htls_max_fragment_length_size(uint8_t code)
{
    if((code>=1) && (code<=4))
    {
        return (size_t)1<<(8+code);
    }
    return 0;
}

static bool htls_cipher_suite_setup(htls_context_t *context,uint16_t suite)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if((info==NULL) || info->flags.tls13)
    {
        return false;
    }
    context->suite_info=info;
    context->cipher_suite=suite;
    context->mac_key_length=info->mac_key_length;
    context->mac_hash=info->mac_hash;
    context->enc_key_length=info->enc_key_length;
    context->fixed_iv_length=info->fixed_iv_length;
    context->tag_length=info->tag_length;
    context->prf_hash=info->prf_hash;
    if((info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA) || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK) || (info->key_exchange==HTLS_KEY_EXCHANGE_DH_ANON))
    {
        uint16_t group=(context->dh_server_group!=0)?context->dh_server_group:HTLS_FFDHE2048;
        if(!htls_dh_setup(context,group))
        {
            return false;
        }
    }
    else if((info->key_exchange==HTLS_KEY_EXCHANGE_PSK) || (info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK))
    {
        if(context->dh_state==NULL)
        {
            context->dh_state=(htls_dh_state_t *)hmalloc(sizeof(htls_dh_state_t));
            if(context->dh_state==NULL)
            {
                return false;
            }
            memset(context->dh_state,0,sizeof(*context->dh_state));
        }
    }
    if(((info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK))
            && (context->htls_tls_role==HTLS_ROLE_CLIENT) && (context->dh_state!=NULL))
    {
        const uint8_t *identity=NULL;
        const uint8_t *psk=NULL;
        size_t identity_length=0;
        size_t psk_length=0;
        if(htls_tls_config_psk_select(&context->htls_tls_config,&identity,&identity_length,&psk,&psk_length))
        {
            context->dh_state->htls_tls_identity=identity;
            context->dh_state->identity_length=identity_length;
            context->dh_state->psk=psk;
            context->dh_state->psk_length=psk_length;
        }
    }
    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        context->prf_hash=HTLS_PRF_TLS10;
    }
    if((info->htls_tls_protection==HTLS_PROTECTION_CBC) && (context->negotiated_version<=HTLS_VERSION_TLS10))
    {
        /* TLS1.0使用隐式IV，IV由密钥块派生。 */
        context->fixed_iv_length=((info->enc_key_length==24) || (info->htls_tls_identifier==HTLS_CIPHER_RSA_IDEA_CBC_SHA))?8:16;
    }
    return true;
}

static void htls_rsa_zero_free(void *pointer,size_t length)
{
    if(pointer!=NULL)
    {
        htls_secure_zero(pointer,length);
        hfree(pointer);
    }
}

#if HTLS_ENABLE_INTERNAL_TEST_API
static size_t htls_test_rsa_modpow_counter=0;
static void htls_test_rsa_modpow_note(void)
{
    htls_test_rsa_modpow_counter++;
}
#else
#define htls_test_rsa_modpow_note() ((void)0)
#endif

static bool htls_rsa_normalize_modulus(const uint8_t *n,size_t n_length,const uint8_t **normalized_n,size_t *key_bytes,size_t *bits)
{
    if((n==NULL) || (n_length==0))
    {
        return false;
    }
    size_t normalized_length=0;
    size_t modulus_bits=0;
    if(!hpss_rsa_modulus_policy_check(n,n_length,&normalized_length,&modulus_bits))
    {
        return false;
    }
    if((normalized_length==0) || (normalized_length>(SIZE_MAX/8)) || (modulus_bits==0))
    {
        return false;
    }
    if(normalized_n!=NULL) *normalized_n=n+(n_length-normalized_length);
    if(key_bytes!=NULL) *key_bytes=normalized_length;
    if(bits!=NULL) *bits=normalized_length*8;
    return true;
}

static bool htls_rsa_field_optional_normalize(const uint8_t *field,size_t length,size_t max_length,const uint8_t **normalized,size_t *normalized_length)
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
    if((effective_length==0) || (effective_length>max_length))
    {
        return false;
    }
    *normalized=&field[offset];
    *normalized_length=effective_length;
    return true;
}

static bool htls_rsa_public_exponent_normalize(const uint8_t *e,size_t e_length,size_t key_bytes,const uint8_t **normalized_e,size_t *normalized_e_length)
{
    if((normalized_e==NULL) || (normalized_e_length==NULL))
    {
        return false;
    }
    *normalized_e=NULL;
    *normalized_e_length=0;
    if(!hpss_rsa_public_exponent_policy_check(e,e_length,key_bytes))
    {
        return false;
    }
    size_t offset=0;
    while((offset<e_length) && (e[offset]==0))
    {
        offset++;
    }
    if(offset>=e_length)
    {
        return false;
    }
    *normalized_e=&e[offset];
    *normalized_e_length=e_length-offset;
    return true;
}

static bool htls_rsa_public_key_validate(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,
        const uint8_t **normalized_n,size_t *key_bytes,const uint8_t **normalized_e,size_t *normalized_e_length)
{
    const uint8_t *nn=NULL;
    size_t kb=0;
    size_t bits=0;
    if(!htls_rsa_normalize_modulus(n,n_length,&nn,&kb,&bits))
    {
        return false;
    }
    if((e==NULL) || (e_length==0))
    {
        return false;
    }
    const uint8_t *ne=NULL;
    size_t ne_length=0;
    if(!htls_rsa_public_exponent_normalize(e,e_length,kb,&ne,&ne_length))
    {
        return false;
    }
    if(normalized_n!=NULL) *normalized_n=nn;
    if(key_bytes!=NULL) *key_bytes=kb;
    if(normalized_e!=NULL) *normalized_e=ne;
    if(normalized_e_length!=NULL) *normalized_e_length=ne_length;
    return true;
}

typedef struct
{
    const uint8_t *n;
    size_t n_length;
    const uint8_t *e;
    size_t e_length;
    const uint8_t *d;
    size_t d_length;
    const uint8_t *p;
    size_t p_length;
    const uint8_t *q;
    size_t q_length;
    const uint8_t *dp;
    size_t dp_length;
    const uint8_t *dq;
    size_t dq_length;
    const uint8_t *qinv;
    size_t qinv_length;
    size_t key_bytes;
    bool has_crt;
} htls_rsa_private_key_view_t;

static const uint8_t htls_rsa_one_byte[]={0x01};

static bool htls_rsa_crt_field_normalize(const uint8_t *field,size_t length,size_t max_length,const uint8_t **normalized,size_t *normalized_length)
{
    if((field==NULL)!=(length==0))
    {
        return false;
    }
    if(length==0)
    {
        if(normalized!=NULL) *normalized=NULL;
        if(normalized_length!=NULL) *normalized_length=0;
        return true;
    }
    return htls_rsa_field_optional_normalize(field,length,max_length,normalized,normalized_length);
}

static bool htls_rsa_private_key_view_build(
    const uint8_t *n,size_t n_length,
    const uint8_t *e,size_t e_length,
    const uint8_t *d,size_t d_length,
    const uint8_t *p,size_t p_length,
    const uint8_t *q,size_t q_length,
    const uint8_t *dp,size_t dp_length,
    const uint8_t *dq,size_t dq_length,
    const uint8_t *qinv,size_t qinv_length,
    htls_rsa_private_key_view_t *view)
{
    if(view==NULL)
    {
        return false;
    }
    memset(view,0,sizeof(*view));
    const uint8_t *nn=NULL;
    size_t kb=0;
    size_t bits=0;
    if(!htls_rsa_normalize_modulus(n,n_length,&nn,&kb,&bits))
    {
        return false;
    }
    view->n=nn;
    view->n_length=kb;
    view->key_bytes=kb;
    const uint8_t *nd=NULL;
    size_t nd_length=0;
    if(!htls_rsa_field_optional_normalize(d,d_length,kb,&nd,&nd_length) || (nd_length==0))
    {
        return false;
    }
    view->d=nd;
    view->d_length=nd_length;
    if((e==NULL) && (e_length!=0))
    {
        return false;
    }
    if(e_length>0)
    {
        const uint8_t *ne=NULL;
        size_t ne_length=0;
        if(!htls_rsa_public_exponent_normalize(e,e_length,kb,&ne,&ne_length))
        {
            return false;
        }
        view->e=ne;
        view->e_length=ne_length;
    }
    bool any_crt=(p!=NULL)||(p_length!=0)||(q!=NULL)||(q_length!=0)
                 ||(dp!=NULL)||(dp_length!=0)||(dq!=NULL)||(dq_length!=0)
                 ||(qinv!=NULL)||(qinv_length!=0);
    if(any_crt)
    {
        if((p==NULL)||(p_length==0)||(q==NULL)||(q_length==0)
                ||(dp==NULL)||(dp_length==0)||(dq==NULL)||(dq_length==0)
                ||(qinv==NULL)||(qinv_length==0))
        {
            return false;
        }
        const uint8_t *np=NULL;
        size_t np_length=0;
        const uint8_t *nq=NULL;
        size_t nq_length=0;
        const uint8_t *ndp=NULL;
        size_t ndp_length=0;
        const uint8_t *ndq=NULL;
        size_t ndq_length=0;
        const uint8_t *nqinv=NULL;
        size_t nqinv_length=0;
        if(!htls_rsa_crt_field_normalize(p,p_length,kb,&np,&np_length)
                || !htls_rsa_crt_field_normalize(q,q_length,kb,&nq,&nq_length)
                || !htls_rsa_crt_field_normalize(dp,dp_length,kb,&ndp,&ndp_length)
                || !htls_rsa_crt_field_normalize(dq,dq_length,kb,&ndq,&ndq_length)
                || !htls_rsa_crt_field_normalize(qinv,qinv_length,kb,&nqinv,&nqinv_length))
        {
            return false;
        }
        if((np_length==0) || (nq_length==0) || (ndp_length==0)
                || (ndq_length==0) || (nqinv_length==0))
        {
            return false;
        }
        if((np_length > (kb/2+1)) || (nq_length > (kb/2+1)))
        {
            return false;
        }
        view->p=np;
        view->p_length=np_length;
        view->q=nq;
        view->q_length=nq_length;
        view->dp=ndp;
        view->dp_length=ndp_length;
        view->dq=ndq;
        view->dq_length=ndq_length;
        view->qinv=nqinv;
        view->qinv_length=nqinv_length;
        view->has_crt=true;
    }
    return true;
}

static bool htls_rsa_private_key_crt_validate(const htls_rsa_private_key_view_t *view)
{
    if((view==NULL) || !view->has_crt || (view->key_bytes==0) || (view->key_bytes>(SIZE_MAX/8)))
    {
        return false;
    }
    size_t bits=view->key_bytes*8;
    size_t crt_size=hrsa_private_key_crt_size(bits);
    if(crt_size==0)
    {
        return false;
    }
    void *crt_buffer=hmalloc(crt_size);
    if(crt_buffer==NULL)
    {
        return false;
    }
    bool crt_ok=false;
    hrsa_private_key_crt_t *crt_key=hrsa_private_key_crt_init(crt_buffer,crt_size,bits);
    if(crt_key!=NULL)
    {
        hrsa_private_key_crt_load_n(crt_key,view->n,view->n_length);
        if(view->e_length>0)
        {
            hrsa_private_key_crt_load_e(crt_key,view->e,view->e_length);
        }
        else
        {
            hrsa_private_key_crt_load_e(crt_key,htls_rsa_one_byte,sizeof(htls_rsa_one_byte));
        }
        hrsa_private_key_crt_load_d(crt_key,view->d,view->d_length);
        hrsa_private_key_crt_load_p(crt_key,view->p,view->p_length);
        hrsa_private_key_crt_load_q(crt_key,view->q,view->q_length);
        hrsa_private_key_crt_load_dp(crt_key,view->dp,view->dp_length);
        hrsa_private_key_crt_load_dq(crt_key,view->dq,view->dq_length);
        hrsa_private_key_crt_load_qinv(crt_key,view->qinv,view->qinv_length);
        crt_ok=hrsa_private_key_crt_is_ok(crt_key);
    }
    htls_rsa_zero_free(crt_buffer,crt_size);
    return crt_ok;
}

static bool htls_rsa_private_key_view_digest(const htls_rsa_private_key_view_t *view,uint8_t digest[32])
{
    if((view==NULL) || (digest==NULL))
    {
        return false;
    }
    hsha2_sha256_context_t hash_context;
    if(hsha2_sha256_starts(&hash_context)!=0)
    {
        return false;
    }
    const struct
    {
        const uint8_t *data;
        size_t length;
    } fields[]=
    {
        {view->n,view->n_length},
        {view->e,view->e_length},
        {view->d,view->d_length},
        {view->p,view->p_length},
        {view->q,view->q_length},
        {view->dp,view->dp_length},
        {view->dq,view->dq_length},
        {view->qinv,view->qinv_length},
    };
    for(size_t i=0; i<(sizeof(fields)/sizeof(fields[0])); i++)
    {
        size_t length=fields[i].length;
        uint8_t encoded[8];
        for(size_t j=0; j<sizeof(encoded); j++)
        {
            encoded[sizeof(encoded)-1-j]=(uint8_t)(length&0xFF);
            length>>=8;
        }
        if(hsha2_sha256_update(&hash_context,encoded,sizeof(encoded))!=0)
        {
            return false;
        }
        if(fields[i].length>0)
        {
            if(hsha2_sha256_update(&hash_context,fields[i].data,fields[i].length)!=0)
            {
                return false;
            }
        }
    }
    hsha2_sha256_t output;
    if(hsha2_sha256_finish(&hash_context,output)!=0)
    {
        return false;
    }
    memcpy(digest,output,32);
    return true;
}

static bool htls_rsa_public_operation(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *input,uint8_t *output,size_t *output_length)
{
    const uint8_t *normalized_n=NULL;
    const uint8_t *normalized_e=NULL;
    size_t key_bytes=0;
    size_t exponent_length=0;
    if((input==NULL) || (output==NULL) || (output_length==NULL)
            || !htls_rsa_public_key_validate(n,n_length,e,e_length,&normalized_n,&key_bytes,&normalized_e,&exponent_length))
    {
        return false;
    }
    if(*output_length<key_bytes)
    {
        return false;
    }
    size_t bits=key_bytes*8;
    size_t public_size=hrsa_public_key_size(bits);
    size_t context_size=hrsa_context_size(bits);
    if((public_size==0) || (context_size==0))
    {
        return false;
    }
    void *public_buffer=hmalloc(public_size);
    void *context_buffer=hmalloc(context_size);
    uint8_t *result_block=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if((public_buffer!=NULL) && (context_buffer!=NULL) && (result_block!=NULL))
    {
        memset(result_block,0,key_bytes);
        hrsa_public_key_t *key=hrsa_public_key_init(public_buffer,public_size,bits);
        hrsa_context_t *rsa_ctx=hrsa_context_init(context_buffer,context_size,bits);
        if((key!=NULL) && (rsa_ctx!=NULL))
        {
            hrsa_public_key_load_n(key,normalized_n,key_bytes);
            hrsa_public_key_load_e(key,normalized_e,exponent_length);
            htls_test_rsa_modpow_note();
            ok=hrsa_decipher(rsa_ctx,result_block,input,key);
        }
    }
    if(ok)
    {
        memcpy(output,result_block,key_bytes);
        *output_length=key_bytes;
    }
    if(result_block!=NULL) htls_rsa_zero_free(result_block,key_bytes);
    if(public_buffer!=NULL) htls_rsa_zero_free(public_buffer,public_size);
    if(context_buffer!=NULL) htls_rsa_zero_free(context_buffer,context_size);
    return ok;
}

static void htls_rsa_crt_set_key(hx509_private_key_t *key,const htls_tls_config_t *config)
{
    if((key==NULL) || (config==NULL))
    {
        return;
    }
    key->rsa_p=config->rsa_p;
    key->rsa_p_length=config->rsa_p_length;
    key->rsa_q=config->rsa_q;
    key->rsa_q_length=config->rsa_q_length;
    key->rsa_dp=config->rsa_dp;
    key->rsa_dp_length=config->rsa_dp_length;
    key->rsa_dq=config->rsa_dq;
    key->rsa_dq_length=config->rsa_dq_length;
    key->rsa_qinv=config->rsa_qinv;
    key->rsa_qinv_length=config->rsa_qinv_length;
}

static bool htls_rsa_private_operation_ex(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t *output_length)
{
    if((input==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    htls_rsa_private_key_view_t view;
    if(!htls_rsa_private_key_view_build(n,n_length,NULL,0,d,d_length,
                                        p,p_length,q,q_length,dp,dp_length,dq,dq_length,qinv,qinv_length,&view))
    {
        return false;
    }
    size_t key_bytes=view.key_bytes;
    if((*output_length<key_bytes) || (input_length==0) || (input_length>key_bytes))
    {
        return false;
    }

    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    uint8_t *cipher_block=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if((data_block!=NULL) && (cipher_block!=NULL))
    {
        memset(data_block,0,key_bytes);
        memcpy(data_block+key_bytes-input_length,input,input_length);
        memset(cipher_block,0,key_bytes);
        size_t bits=key_bytes*8;
        if(view.has_crt)
        {
            size_t crt_key_size=hrsa_private_key_crt_size(bits);
            if(crt_key_size>0)
            {
                void *crt_key_buffer=hmalloc(crt_key_size);
                if(crt_key_buffer!=NULL)
                {
                    hrsa_private_key_crt_t *crt_key=hrsa_private_key_crt_init(crt_key_buffer,crt_key_size,bits);
                    if(crt_key!=NULL)
                    {
                        hrsa_private_key_crt_load_n(crt_key,view.n,view.n_length);
                        hrsa_private_key_crt_load_e(crt_key,htls_rsa_one_byte,sizeof(htls_rsa_one_byte));
                        hrsa_private_key_crt_load_d(crt_key,view.d,view.d_length);
                        hrsa_private_key_crt_load_p(crt_key,view.p,view.p_length);
                        hrsa_private_key_crt_load_q(crt_key,view.q,view.q_length);
                        hrsa_private_key_crt_load_dp(crt_key,view.dp,view.dp_length);
                        hrsa_private_key_crt_load_dq(crt_key,view.dq,view.dq_length);
                        hrsa_private_key_crt_load_qinv(crt_key,view.qinv,view.qinv_length);
                        if(hrsa_private_key_crt_is_ok(crt_key))
                        {
                            hrsa_crt_context_t *crt_ctx=hrsa_crt_context_create_for_bits(bits);
                            if(crt_ctx!=NULL)
                            {
                                htls_test_rsa_modpow_note();
                                ok=hrsa_encipher_crt(crt_ctx,cipher_block,data_block,crt_key);
                                hrsa_crt_context_destroy(crt_ctx);
                            }
                        }
                    }
                    htls_rsa_zero_free(crt_key_buffer,crt_key_size);
                }
            }
        }
        else
        {
            size_t private_size=hrsa_private_key_size(bits);
            size_t context_size=hrsa_context_size(bits);
            if((private_size>0) && (context_size>0))
            {
                void *key_buffer=hmalloc(private_size);
                void *context_buffer=hmalloc(context_size);
                if((key_buffer!=NULL) && (context_buffer!=NULL))
                {
                    hrsa_private_key_t *key=hrsa_private_key_init(key_buffer,private_size,bits);
                    hrsa_context_t *rsa_ctx=hrsa_context_init(context_buffer,context_size,bits);
                    if((key!=NULL) && (rsa_ctx!=NULL))
                    {
                        hrsa_private_key_load_n(key,view.n,view.n_length);
                        hrsa_private_key_load_d(key,view.d,view.d_length);
                        if(hrsa_private_key_is_ok(key))
                        {
                            htls_test_rsa_modpow_note();
                            ok=hrsa_encipher(rsa_ctx,cipher_block,data_block,key);
                        }
                    }
                }
                if(key_buffer!=NULL) htls_rsa_zero_free(key_buffer,private_size);
                if(context_buffer!=NULL) htls_rsa_zero_free(context_buffer,context_size);
            }
        }
    }
    if(ok)
    {
        memcpy(output,cipher_block,key_bytes);
        *output_length=key_bytes;
    }
    if(data_block!=NULL) htls_rsa_zero_free(data_block,key_bytes);
    if(cipher_block!=NULL) htls_rsa_zero_free(cipher_block,key_bytes);
    return ok;
}

static bool htls_rsa_key_size(const uint8_t *n,size_t n_length,size_t *key_bytes)
{
    if(key_bytes==NULL)
    {
        return false;
    }
    return htls_rsa_normalize_modulus(n,n_length,NULL,key_bytes,NULL);
}

static bool htls_rsa_digest_info(uint8_t hash_algorithm,const uint8_t *hash,size_t hash_length,uint8_t *digest_info,size_t *digest_info_length)
{
    static const uint8_t prefix_sha1[]=
    {
        0x30,0x21,0x30,0x09,0x06,0x05,0x2b,0x0e,0x03,0x02,0x1a,0x05,0x00,0x04,0x14
    };
    static const uint8_t prefix_sha256[]=
    {
        0x30,0x31,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01,0x05,0x00,0x04,0x20
    };
    static const uint8_t prefix_sha384[]=
    {
        0x30,0x41,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x02,0x05,0x00,0x04,0x30
    };
    static const uint8_t prefix_sha512[]=
    {
        0x30,0x51,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03,0x05,0x00,0x04,0x40
    };
    const uint8_t *prefix=NULL;
    size_t prefix_length=0;
    size_t expected_length=0;
    switch(hash_algorithm)
    {
    case 2:
        prefix=prefix_sha1;
        prefix_length=sizeof(prefix_sha1);
        expected_length=20;
        break;
    case 4:
        prefix=prefix_sha256;
        prefix_length=sizeof(prefix_sha256);
        expected_length=32;
        break;
    case 5:
        prefix=prefix_sha384;
        prefix_length=sizeof(prefix_sha384);
        expected_length=48;
        break;
    case 6:
        prefix=prefix_sha512;
        prefix_length=sizeof(prefix_sha512);
        expected_length=64;
        break;
    default:
        return false;
    }
    if(hash_length!=expected_length)
    {
        return false;
    }
    memcpy(digest_info,prefix,prefix_length);
    memcpy(digest_info+prefix_length,hash,hash_length);
    *digest_info_length=prefix_length+hash_length;
    return true;
}

static bool htls_rsa_verify_hash(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *hash,size_t hash_length,const uint8_t *signature,size_t signature_length)
{
    uint8_t digest_info[128];
    size_t digest_info_length=0;
    if((signature==NULL) || !htls_rsa_digest_info(hash_algorithm,hash,hash_length,digest_info,&digest_info_length))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_public_key_validate(n,n_length,e,e_length,NULL,&key_bytes,NULL,NULL))
    {
        return false;
    }
    if(signature_length!=key_bytes)
    {
        return false;
    }
    uint8_t *input=(uint8_t *)hmalloc(key_bytes);
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if((input!=NULL) && (data_block!=NULL))
    {
        memset(input,0,key_bytes);
        memset(data_block,0,key_bytes);
        memcpy(input,signature,key_bytes);
        size_t output_length=key_bytes;
        if(htls_rsa_public_operation(n,n_length,e,e_length,input,data_block,&output_length))
        {
            const uint8_t *value=NULL;
            size_t value_length=0;
            if(hpkcs1_check_padding_ex(data_block,key_bytes,&value,&value_length,HPKCS1_BT_TYPE_1,true))
            {
                ok=(value_length==digest_info_length) && (htls_secure_equal(value,digest_info,digest_info_length));
            }
        }
    }
    if(input!=NULL) htls_rsa_zero_free(input,key_bytes);
    if(data_block!=NULL) htls_rsa_zero_free(data_block,key_bytes);
    return ok;
}

static bool htls_rsa_verify_message(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    uint8_t hash[64];
    size_t hash_length=0;
    switch(hash_algorithm)
    {
    case 2:
    {
        hsha1_sha_t digest;
        if(hsha1_sha(message,message_length,digest)!=0)
        {
            return false;
        }
        memcpy(hash,digest,20);
        hash_length=20;
    }
    break;
    case 4:
    {
        hsha2_sha256_t digest;
        if(hsha2_sha256(message,message_length,digest)!=0)
        {
            return false;
        }
        memcpy(hash,digest,32);
        hash_length=32;
    }
    break;
    case 5:
    {
        hsha2_sha384_t digest;
        if(hsha2_sha384(message,message_length,digest)!=0)
        {
            return false;
        }
        memcpy(hash,digest,48);
        hash_length=48;
    }
    break;
    case 6:
    {
        hsha2_sha512_t digest;
        if(hsha2_sha512(message,message_length,digest)!=0)
        {
            return false;
        }
        memcpy(hash,digest,64);
        hash_length=64;
    }
    break;
    default:
        return false;
    }
    return htls_rsa_verify_hash(hash_algorithm,n,n_length,e,e_length,hash,hash_length,signature,signature_length);
}

static bool htls_rsa_sign_hash_ex(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length)
{
    uint8_t digest_info[128];
    size_t digest_info_length=0;
    if(signature_length==NULL)
    {
        return false;
    }
    size_t capacity=*signature_length;
    *signature_length=0;
    if((signature==NULL)
            || !htls_rsa_digest_info(hash_algorithm,hash,hash_length,digest_info,&digest_info_length))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_key_size(n,n_length,&key_bytes))
    {
        return false;
    }
    if(capacity<key_bytes)
    {
        return false;
    }
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    uint8_t *cipher=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if((data_block!=NULL) && (cipher!=NULL))
    {
        memset(data_block,0,key_bytes);
        memset(cipher,0,key_bytes);
        size_t output_length=key_bytes;
        if(hpkcs1_padding(data_block,key_bytes,digest_info,digest_info_length,HPKCS1_BT_TYPE_1)
                && htls_rsa_private_operation_ex(n,n_length,d,d_length,p,p_length,q,q_length,dp,dp_length,dq,dq_length,qinv,qinv_length,data_block,key_bytes,cipher,&output_length)
                && (output_length==key_bytes))
        {
            memcpy(signature,cipher,key_bytes);
            *signature_length=key_bytes;
            ok=true;
        }
    }
    if(data_block!=NULL) htls_rsa_zero_free(data_block,key_bytes);
    if(cipher!=NULL) htls_rsa_zero_free(cipher,key_bytes);
    return ok;
}

static bool htls_rsa_sign_hash_config(const htls_tls_config_t *config,uint8_t hash_algorithm,const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    if(config==NULL)
    {
        *signature_length=0;
        return false;
    }
    if(config->hsm_key!=NULL)
    {
        *signature_length=0;
        return false;
    }
    return htls_rsa_sign_hash_ex(hash_algorithm,config->rsa_n,config->rsa_n_length,config->rsa_d,config->rsa_d_length,
                                 config->rsa_p,config->rsa_p_length,config->rsa_q,config->rsa_q_length,
                                 config->rsa_dp,config->rsa_dp_length,config->rsa_dq,config->rsa_dq_length,
                                 config->rsa_qinv,config->rsa_qinv_length,hash,hash_length,signature,signature_length);
}

static bool htls_rsa_sign_raw_config(const htls_tls_config_t *config,const uint8_t *data,size_t data_length,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    size_t capacity=*signature_length;
    *signature_length=0;
    if((config==NULL) || (config->rsa_n==NULL) || (config->rsa_d==NULL)
            || (config->hsm_key!=NULL)
            || (data==NULL) || (signature==NULL))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_key_size(config->rsa_n,config->rsa_n_length,&key_bytes))
    {
        return false;
    }
    if(capacity<key_bytes)
    {
        return false;
    }
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    uint8_t *cipher=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if((data_block!=NULL) && (cipher!=NULL))
    {
        memset(data_block,0,key_bytes);
        memset(cipher,0,key_bytes);
        size_t output_length=key_bytes;
        if(hpkcs1_padding(data_block,key_bytes,data,data_length,HPKCS1_BT_TYPE_1)
                && htls_rsa_private_operation_ex(config->rsa_n,config->rsa_n_length,config->rsa_d,config->rsa_d_length,
                                                 config->rsa_p,config->rsa_p_length,config->rsa_q,config->rsa_q_length,
                                                 config->rsa_dp,config->rsa_dp_length,config->rsa_dq,config->rsa_dq_length,
                                                 config->rsa_qinv,config->rsa_qinv_length,data_block,key_bytes,cipher,&output_length)
                && (output_length==key_bytes))
        {
            memcpy(signature,cipher,key_bytes);
            *signature_length=key_bytes;
            ok=true;
        }
    }
    if(data_block!=NULL) htls_rsa_zero_free(data_block,key_bytes);
    if(cipher!=NULL) htls_rsa_zero_free(cipher,key_bytes);
    return ok;
}

static bool htls_rsa_verify_raw(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *data,size_t data_length,const uint8_t *signature,size_t signature_length)
{
    if((signature==NULL) || ((data==NULL) && (data_length!=0)))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_public_key_validate(n,n_length,e,e_length,NULL,&key_bytes,NULL,NULL))
    {
        return false;
    }
    if(signature_length!=key_bytes)
    {
        return false;
    }
    uint8_t *input=(uint8_t *)hmalloc(key_bytes);
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if((input!=NULL) && (data_block!=NULL))
    {
        memset(input,0,key_bytes);
        memset(data_block,0,key_bytes);
        memcpy(input,signature,key_bytes);
        size_t output_length=key_bytes;
        if(htls_rsa_public_operation(n,n_length,e,e_length,input,data_block,&output_length))
        {
            const uint8_t *value=NULL;
            size_t value_length=0;
            if(hpkcs1_check_padding_ex(data_block,key_bytes,&value,&value_length,HPKCS1_BT_TYPE_1,true))
            {
                ok=(value_length==data_length) && (htls_secure_equal(value,data,data_length));
            }
        }
    }
    if(input!=NULL) htls_rsa_zero_free(input,key_bytes);
    if(data_block!=NULL) htls_rsa_zero_free(data_block,key_bytes);
    return ok;
}

static bool htls_rsa_encrypt_premaster(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *premaster,uint8_t *cipher,size_t *cipher_length)
{
    if((premaster==NULL) || (cipher==NULL) || (cipher_length==NULL))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_public_key_validate(n,n_length,e,e_length,NULL,&key_bytes,NULL,NULL))
    {
        return false;
    }
    if(key_bytes<51)
    {
        return false;
    }
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    uint8_t *cipher_block=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if((data_block!=NULL) && (cipher_block!=NULL))
    {
        memset(data_block,0,key_bytes);
        memset(cipher_block,0,key_bytes);
        size_t output_length=key_bytes;
        if(hpkcs1_padding(data_block,key_bytes,premaster,48,HPKCS1_BT_TYPE_2)
                && htls_rsa_public_operation(n,n_length,e,e_length,data_block,cipher_block,&output_length)
                && (output_length==key_bytes))
        {
            memcpy(cipher,cipher_block,key_bytes);
            *cipher_length=key_bytes;
            ok=true;
        }
    }
    if(data_block!=NULL) htls_rsa_zero_free(data_block,key_bytes);
    if(cipher_block!=NULL) htls_rsa_zero_free(cipher_block,key_bytes);
    return ok;
}

static bool htls_rsa_decrypt_premaster_ex(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *cipher,size_t cipher_length,uint8_t *premaster)
{
    if((cipher==NULL) || (premaster==NULL))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_key_size(n,n_length,&key_bytes))
    {
        return false;
    }
    if(key_bytes<51)
    {
        return false;
    }
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    bool ok=false;
    if(data_block!=NULL)
    {
        memset(data_block,0,key_bytes);
        size_t output_length=key_bytes;
        if(htls_rsa_private_operation_ex(n,n_length,d,d_length,p,p_length,q,q_length,dp,dp_length,dq,dq_length,qinv,qinv_length,cipher,cipher_length,data_block,&output_length))
        {
            const uint8_t *data=NULL;
            size_t data_length=0;
            if(hpkcs1_check_padding_ex(data_block,key_bytes,&data,&data_length,HPKCS1_BT_TYPE_2,true)
                    && (data_length==48))
            {
                memcpy(premaster,data,48);
                ok=true;
            }
        }
    }
    if(data_block!=NULL) htls_rsa_zero_free(data_block,key_bytes);
    return ok;
}

static bool htls_rsa_decrypt_premaster_config(const htls_tls_config_t *config,const uint8_t *cipher,size_t cipher_length,uint8_t *premaster)
{
    if((config==NULL) || (config->hsm_key!=NULL))
    {
        return false;
    }
    return htls_rsa_decrypt_premaster_ex(config->rsa_n,config->rsa_n_length,config->rsa_d,config->rsa_d_length,
                                         config->rsa_p,config->rsa_p_length,config->rsa_q,config->rsa_q_length,
                                         config->rsa_dp,config->rsa_dp_length,config->rsa_dq,config->rsa_dq_length,
                                         config->rsa_qinv,config->rsa_qinv_length,cipher,cipher_length,premaster);
}

static bool htls_rsa_pss_verify_dynamic(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,
                                        hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,
                                        const uint8_t *message,size_t message_length,
                                        const uint8_t *signature,size_t signature_length,
                                        size_t salt_length,bool enforce_salt_length)
{
    if((n==NULL) || (n_length==0) || (e==NULL) || (e_length==0)
            || (signature==NULL) || ((message==NULL) && (message_length!=0)))
    {
        return false;
    }
    const uint8_t *normalized_n=NULL;
    const uint8_t *normalized_e=NULL;
    size_t key_bytes=0;
    size_t normalized_e_length=0;
    if(!htls_rsa_public_key_validate(n,n_length,e,e_length,&normalized_n,&key_bytes,&normalized_e,&normalized_e_length))
    {
        return false;
    }
    hpss_dynamic_key_t key;
    memset(&key,0,sizeof(key));
    key.n=normalized_n;
    key.n_length=key_bytes;
    key.e=normalized_e;
    key.e_length=normalized_e_length;
    size_t mod_bits=hpss_dynamic_modulus_bits(&key);
    if((mod_bits<=1) || (key_bytes!=(hpss_dynamic_key_bits(&key)/8)))
    {
        return false;
    }
    hpss_dynamic_context_t *ctx=hpss_dynamic_context_create(key_bytes);
    if(ctx==NULL)
    {
        return false;
    }
    bool ok=false;
    if(enforce_salt_length)
    {
        ok=hpss_dynamic_verify_with_salt_length_ex(ctx,hash,mgf1_hash,message,message_length,&key,signature,signature_length,salt_length);
    }
    else
    {
        ok=hpss_dynamic_verify_ex(ctx,hash,mgf1_hash,message,message_length,&key,signature,signature_length);
    }
    hpss_dynamic_context_destroy(ctx);
    return ok;
}

static bool htls_dh_group_prime(uint16_t group,const uint8_t **prime,size_t *prime_length)
{
    switch(group)
    {
    case HTLS_FFDHE2048:
        *prime=htls_ffdhe2048_p;
        *prime_length=sizeof(htls_ffdhe2048_p);
        return true;
    case HTLS_FFDHE3072:
        *prime=htls_ffdhe3072_p;
        *prime_length=sizeof(htls_ffdhe3072_p);
        return true;
    case HTLS_FFDHE4096:
        *prime=htls_ffdhe4096_p;
        *prime_length=sizeof(htls_ffdhe4096_p);
        return true;
    case HTLS_FFDHE6144:
        *prime=htls_ffdhe6144_p;
        *prime_length=sizeof(htls_ffdhe6144_p);
        return true;
    case HTLS_FFDHE8192:
        *prime=htls_ffdhe8192_p;
        *prime_length=sizeof(htls_ffdhe8192_p);
        return true;
    case HTLS_MODP2048:
        *prime=htls_modp2048_p;
        *prime_length=sizeof(htls_modp2048_p);
        return true;
    default:
        break;
    }
    return false;
}

static bool htls_dh_mod_pow(const uint8_t *prime,size_t prime_length,
                           const uint8_t *base,size_t base_length,
                           const uint8_t *exponent,size_t exponent_length,
                           uint8_t *output)
{
    if((prime==NULL) || (base==NULL) || (exponent==NULL) || (output==NULL)
            || (prime_length==0) || (prime_length>1024)
            || (base_length==0) || (base_length>1024)
            || (exponent_length==0) || (exponent_length>1024))
    {
        return false;
    }
    if(prime_length<=128)
    {
        if((base_length>256) || (exponent_length>256)) return false;
        huint2048_t p,b,x,r;
        huint2048_load_be(&p,prime,prime_length);
        huint2048_load_be(&b,base,base_length);
        huint2048_load_be(&x,exponent,exponent_length);
        huint2048_power_mod_with_stack(&r,&b,&x,&p);
        huint2048_store_be(&r,output,prime_length);
        return true;
    }
    if(prime_length<=256)
    {
        if((base_length>512) || (exponent_length>512)) return false;
        huint4096_t p,b,x,r;
        huint4096_load_be(&p,prime,prime_length);
        huint4096_load_be(&b,base,base_length);
        huint4096_load_be(&x,exponent,exponent_length);
        huint4096_power_mod_with_stack(&r,&b,&x,&p);
        huint4096_store_be(&r,output,prime_length);
        return true;
    }
    if(prime_length<=384)
    {
        if((base_length>768) || (exponent_length>768)) return false;
        huint6144_t p,b,x,r;
        huint6144_load_be(&p,prime,prime_length);
        huint6144_load_be(&b,base,base_length);
        huint6144_load_be(&x,exponent,exponent_length);
        huint6144_power_mod_with_stack(&r,&b,&x,&p);
        huint6144_store_be(&r,output,prime_length);
        return true;
    }
    if(prime_length<=512)
    {
        if((base_length>1024) || (exponent_length>1024)) return false;
        huint8192_t p,b,x,r;
        huint8192_load_be(&p,prime,prime_length);
        huint8192_load_be(&b,base,base_length);
        huint8192_load_be(&x,exponent,exponent_length);
        huint8192_power_mod_with_stack(&r,&b,&x,&p);
        huint8192_store_be(&r,output,prime_length);
        return true;
    }
    if(prime_length<=768)
    {
        huint12288_t p,b,x,r;
        huint12288_load_be(&p,prime,prime_length);
        huint12288_load_be(&b,base,base_length);
        huint12288_load_be(&x,exponent,exponent_length);
        huint12288_power_mod_with_stack(&r,&b,&x,&p);
        huint12288_store_be(&r,output,prime_length);
        return true;
    }
    huint16384_t p,b,x,r;
    huint16384_load_be(&p,prime,prime_length);
    huint16384_load_be(&b,base,base_length);
    huint16384_load_be(&x,exponent,exponent_length);
    huint16384_power_mod_with_stack(&r,&b,&x,&p);
    huint16384_store_be(&r,output,prime_length);
    return true;
}

static bool htls_dh_setup(htls_context_t *context,uint16_t group)
{
    if(context->dh_state==NULL)
    {
        context->dh_state=(htls_dh_state_t *)hmalloc(sizeof(htls_dh_state_t));
        if(context->dh_state==NULL)
        {
            return false;
        }
        memset(context->dh_state,0,sizeof(*context->dh_state));
    }
    const uint8_t *psk=context->dh_state->psk;
    size_t psk_length=context->dh_state->psk_length;
    const uint8_t *identity=context->dh_state->htls_tls_identity;
    size_t identity_length=context->dh_state->identity_length;
    memset(context->dh_state,0,sizeof(*context->dh_state));
    context->dh_state->psk=psk;
    context->dh_state->psk_length=psk_length;
    context->dh_state->htls_tls_identity=identity;
    context->dh_state->identity_length=identity_length;
    const uint8_t *prime=NULL;
    size_t prime_length=0;
    if(!htls_dh_group_prime(group,&prime,&prime_length))
    {
        return false;
    }
    context->dh_state->htls_tls_group=group;
    memcpy(context->dh_state->htls_tls_prime,prime,prime_length);
    context->dh_state->prime_length=prime_length;
    context->dh_state->generator[0]=2;
    context->dh_state->generator_length=1;
    return true;
}

static size_t htls_dh_strip_leading_zeros(const uint8_t *data,size_t length)
{
    size_t offset=0;
    while((offset<length) && (data[offset]==0))
    {
        offset++;
    }
    return offset;
}

static bool htls_dh_setup_params(htls_context_t *context,const uint8_t *prime,size_t prime_length,
                                 const uint8_t *generator,size_t generator_length)
{
    if((context==NULL) || (prime==NULL) || (generator==NULL)
            || (prime_length<128) || (prime_length>1024)
            || (generator_length==0) || (generator_length>prime_length)
            || (prime[0]==0) || ((prime[prime_length-1]&1)==0))
    {
        return false;
    }
    if(!htls_dh_peer_public_valid(generator,generator_length,prime,prime_length))
    {
        return false;
    }
    if(context->dh_state==NULL)
    {
        context->dh_state=(htls_dh_state_t *)hmalloc(sizeof(htls_dh_state_t));
        if(context->dh_state==NULL)
        {
            return false;
        }
        memset(context->dh_state,0,sizeof(*context->dh_state));
    }
    const uint8_t *psk=context->dh_state->psk;
    size_t psk_length=context->dh_state->psk_length;
    const uint8_t *identity=context->dh_state->htls_tls_identity;
    size_t identity_length=context->dh_state->identity_length;
    memset(context->dh_state,0,sizeof(*context->dh_state));
    context->dh_state->psk=psk;
    context->dh_state->psk_length=psk_length;
    context->dh_state->htls_tls_identity=identity;
    context->dh_state->identity_length=identity_length;
    context->dh_state->htls_tls_group=0;
    memcpy(context->dh_state->htls_tls_prime,prime,prime_length);
    context->dh_state->prime_length=prime_length;
    memcpy(context->dh_state->generator,generator,generator_length);
    context->dh_state->generator_length=generator_length;
    return true;
}

static bool htls_dh_setup_public(htls_context_t *context,const uint8_t *prime,size_t prime_length,
                                 const uint8_t *generator,size_t generator_length,
                                 const uint8_t *peer_public,size_t peer_public_length)
{
    if((peer_public==NULL) || (peer_public_length==0) || (peer_public_length>1024))
    {
        return false;
    }
    if(!htls_dh_setup_params(context,prime,prime_length,generator,generator_length))
    {
        return false;
    }
    if(!htls_dh_peer_public_valid(peer_public,peer_public_length,prime,prime_length))
    {
        return false;
    }
    memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
    context->dh_state->peer_public_length=peer_public_length;
    return true;
}

static bool htls_dh_setup_static_private(htls_context_t *context,const uint8_t *prime,size_t prime_length,
                                         const uint8_t *generator,size_t generator_length,
                                         const uint8_t *private_key,size_t private_key_length)
{
    if((context!=NULL) && (context->htls_tls_config.hsm_key!=NULL))
    {
        if(!htls_dh_setup_params(context,prime,prime_length,generator,generator_length))
        {
            return false;
        }
        context->dh_state->flags.static_key=true;
        context->dh_state->private_key_length=0;
        return true;
    }
    if((private_key==NULL) || (private_key_length==0) || (private_key_length>1024))
    {
        return false;
    }
    size_t offset=htls_dh_strip_leading_zeros(private_key,private_key_length);
    private_key+=offset;
    private_key_length-=offset;
    if((private_key_length==0) || (private_key_length>1024)
            || !htls_dh_setup_params(context,prime,prime_length,generator,generator_length)
            || !htls_dh_peer_public_valid(private_key,private_key_length,prime,prime_length))
    {
        return false;
    }
    memcpy(context->dh_state->private_key,private_key,private_key_length);
    context->dh_state->private_key_length=private_key_length;
    context->dh_state->flags.static_key=true;
    return true;
}

static bool htls_dh_bytes_equal_normalized(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    size_t left_offset=htls_dh_strip_leading_zeros(left,left_length);
    size_t right_offset=htls_dh_strip_leading_zeros(right,right_length);
    left+=left_offset;
    left_length-=left_offset;
    right+=right_offset;
    right_length-=right_offset;
    return (left_length==right_length)
           && ((left_length==0) || (memcmp(left,right,left_length)==0));
}

static bool htls_dh_verify_private_public(htls_context_t *context,const uint8_t *public_key,size_t public_key_length)
{
    if((context==NULL) || (context->dh_state==NULL) || (public_key==NULL) || (public_key_length==0))
    {
        return false;
    }
    uint8_t derived[1026];
    size_t derived_length=sizeof(derived);
    bool ok=false;
    if((context->htls_tls_config.hsm_key!=NULL) && context->dh_state->flags.static_key)
    {
        if(!htls_hsm_dh_derive(context,
                               context->dh_state->htls_tls_prime,context->dh_state->prime_length,
                               context->dh_state->generator,context->dh_state->generator_length,
                               context->dh_state->generator,context->dh_state->generator_length,
                               derived,&derived_length))
        {
            htls_secure_zero(derived,sizeof(derived));
            return false;
        }
        ok=htls_dh_bytes_equal_normalized(derived,derived_length,public_key,public_key_length);
    }
    else
    {
        if(!htls_dh_mod_pow(context->dh_state->htls_tls_prime,context->dh_state->prime_length,
                            context->dh_state->generator,context->dh_state->generator_length,
                            context->dh_state->private_key,context->dh_state->private_key_length,derived))
        {
            htls_secure_zero(derived,sizeof(derived));
            return false;
        }
        ok=htls_dh_bytes_equal_normalized(derived,context->dh_state->prime_length,public_key,public_key_length);
    }
    htls_secure_zero(derived,sizeof(derived));
    return ok;
}

static bool htls_dh_generate_key(htls_context_t *context)
{
    if((context->dh_state==NULL) || (context->dh_state->prime_length==0)
            || (context->dh_state->generator_length==0))
    {
        return false;
    }
    size_t prime_length=context->dh_state->prime_length;
    /*
     * RFC7919要求私钥指数长度不低于安全强度的两倍：
     * ffdhe3072至少275位、ffdhe4096至少325位、ffdhe6144至少375位、
     * ffdhe8192至少400位。取满足要求的最小字节数控制纯软件模幂耗时。
     */
    size_t private_length=32;
    if(prime_length>=1024)
    {
        private_length=50; /* ffdhe8192：400位 */
    }
    else if(prime_length>=768)
    {
        private_length=47; /* ffdhe6144：376位 */
    }
    else if(prime_length>=512)
    {
        private_length=48; /* ffdhe4096：384位 */
    }
    else if(prime_length>=384)
    {
        private_length=35; /* ffdhe3072：280位 */
    }
    htls_random(context,context->dh_state->private_key,private_length);
    context->dh_state->private_key[0]|=0x80;
    context->dh_state->private_key_length=private_length;
    bool ok=htls_dh_mod_pow(context->dh_state->htls_tls_prime,prime_length,
                            context->dh_state->generator,context->dh_state->generator_length,
                            context->dh_state->private_key,private_length,
                            context->dh_state->public_key);
    if(ok)
    {
        context->dh_state->public_key_length=prime_length;
    }
    return ok;
}

bool htls_dh_peer_public_valid(const uint8_t *peer,size_t peer_length,const uint8_t *prime,size_t prime_length)
{
    if((peer==NULL) || (prime==NULL) || (peer_length==0) || (prime_length==0)
            || (peer_length>prime_length))
    {
        return false;
    }
    bool nonzero=false;
    bool is_one=true;
    for(size_t i=0; i<peer_length; i++)
    {
        if(peer[i]!=0)
        {
            nonzero=true;
        }
        uint8_t expected=(i+1==peer_length)?1:0;
        if(peer[i]!=expected)
        {
            is_one=false;
        }
    }
    if(!nonzero || is_one)
    {
        return false;
    }
    if(peer_length==prime_length)
    {
        if(memcmp(peer,prime,prime_length)>=0)
        {
            return false;
        }
        uint8_t prime_minus_one[1024];
        if(prime_length>sizeof(prime_minus_one))
        {
            return false;
        }
        memcpy(prime_minus_one,prime,prime_length);
        for(size_t i=prime_length; i>0; i--)
        {
            if(prime_minus_one[i-1]!=0)
            {
                prime_minus_one[i-1]--;
                break;
            }
            prime_minus_one[i-1]=0xFF;
        }
        bool is_prime_minus_one=(memcmp(peer,prime_minus_one,prime_length)==0);
        htls_secure_zero(prime_minus_one,sizeof(prime_minus_one));
        if(is_prime_minus_one)
        {
            return false;
        }
    }
    return true;
}

static size_t htls_dh_secret_trim(uint8_t *secret,size_t length)
{
    if((secret==NULL) || (length==0))
    {
        return 0;
    }
    size_t offset=0;
    while((offset+1<length) && (secret[offset]==0))
    {
        offset++;
    }
    if(offset>0)
    {
        memmove(secret,secret+offset,length-offset);
        memset(secret+length-offset,0,offset);
    }
    return length-offset;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
size_t htls_internal_test_dh_secret_trim(uint8_t *secret,size_t length)
{
    return htls_dh_secret_trim(secret,length);
}

bool htls_internal_test_dh_peer_public_valid(const uint8_t *peer,size_t peer_length,const uint8_t *prime,size_t prime_length)
{
    return htls_dh_peer_public_valid(peer,peer_length,prime,prime_length);
}

const uint8_t *htls_internal_test_ffdhe_prime(uint16_t group,size_t *length)
{
    const uint8_t *prime=NULL;
    size_t prime_length=0;
    if(!htls_dh_group_prime(group,&prime,&prime_length))
    {
        return NULL;
    }
    if(length!=NULL)
    {
        *length=prime_length;
    }
    return prime;
}

bool htls_internal_test_rsa_verify_hash(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *hash,size_t hash_length,const uint8_t *signature,size_t signature_length)
{
    return htls_rsa_verify_hash(hash_algorithm,n,n_length,e,e_length,hash,hash_length,signature,signature_length);
}

bool htls_internal_test_rsa_verify_message(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    return htls_rsa_verify_message(hash_algorithm,n,n_length,e,e_length,message,message_length,signature,signature_length);
}

bool htls_internal_test_rsa_sign_hash_ex(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length)
{
    return htls_rsa_sign_hash_ex(hash_algorithm,n,n_length,d,d_length,p,p_length,q,q_length,dp,dp_length,dq,dq_length,qinv,qinv_length,hash,hash_length,signature,signature_length);
}

bool htls_internal_test_rsa_pss_verify_message(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,
        uint8_t hash,uint8_t mgf1_hash,const uint8_t *message,size_t message_length,
        const uint8_t *signature,size_t signature_length,size_t salt_length,bool enforce_salt_length)
{
    return htls_rsa_pss_verify_dynamic(n,n_length,e,e_length,(hpss_hash_algorithm_t)hash,(hpss_hash_algorithm_t)mgf1_hash,
                                       message,message_length,signature,signature_length,salt_length,enforce_salt_length);
}

bool htls_internal_test_rsa_encrypt_premaster(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *premaster,uint8_t *cipher,size_t *cipher_length)
{
    return htls_rsa_encrypt_premaster(n,n_length,e,e_length,premaster,cipher,cipher_length);
}

bool htls_internal_test_rsa_decrypt_premaster_ex(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *cipher,size_t cipher_length,uint8_t *premaster)
{
    return htls_rsa_decrypt_premaster_ex(n,n_length,d,d_length,p,p_length,q,q_length,dp,dp_length,dq,dq_length,qinv,qinv_length,cipher,cipher_length,premaster);
}
bool htls_internal_test_rsa_sign_raw_config(const htls_tls_config_t *config,const uint8_t *data,size_t data_length,uint8_t *signature,size_t *signature_length)
{
    return htls_rsa_sign_raw_config(config,data,data_length,signature,signature_length);
}
void htls_internal_test_rsa_modpow_reset(void)
{
    htls_test_rsa_modpow_counter=0;
}
size_t htls_internal_test_rsa_modpow_count(void)
{
    return htls_test_rsa_modpow_counter;
}
#endif

static bool htls_dh_compute_secret(htls_context_t *context)
{
    if((context->dh_state==NULL) || (context->dh_state->prime_length==0)
            || (context->dh_state->peer_public_length==0))
    {
        return false;
    }
    bool hsm_static=(context->htls_tls_config.hsm_key!=NULL) && context->dh_state->flags.static_key;
    if(!hsm_static && (context->dh_state->private_key_length==0))
    {
        return false;
    }
    size_t prime_length=context->dh_state->prime_length;
    if(!htls_dh_peer_public_valid(context->dh_state->peer_public,context->dh_state->peer_public_length,
                                  context->dh_state->htls_tls_prime,context->dh_state->prime_length))
    {
        return false;
    }
    bool ok=false;
    if(hsm_static)
    {
        size_t secret_length=sizeof(context->dh_state->htls_tls_secret);
        ok=htls_hsm_dh_derive(context,
                              context->dh_state->htls_tls_prime,prime_length,
                              context->dh_state->generator,context->dh_state->generator_length,
                              context->dh_state->peer_public,context->dh_state->peer_public_length,
                              context->dh_state->htls_tls_secret,&secret_length);
        if(ok && (secret_length>1024))
        {
            /* 共享密钥长度不得超过最大DH素数长度。 */
            ok=false;
        }
        if(ok)
        {
            context->dh_state->secret_length=htls_dh_secret_trim(context->dh_state->htls_tls_secret,secret_length);
        }
    }
    else
    {
        ok=htls_dh_mod_pow(context->dh_state->htls_tls_prime,prime_length,
                           context->dh_state->peer_public,context->dh_state->peer_public_length,
                           context->dh_state->private_key,context->dh_state->private_key_length,
                           context->dh_state->htls_tls_secret);
        if(ok)
        {
            /*
             * TLS1.2/DTLS1.2 的 DHE premaster 为共享密钥的最小大端表示，
             * 需去掉前导零字节；仅 TLS1.3 才按素数长度补零。
             */
            context->dh_state->secret_length=htls_dh_secret_trim(context->dh_state->htls_tls_secret,prime_length);
        }
    }
    return ok;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_dh_shared_secret_padded(uint16_t group,const uint8_t *private_key,size_t private_length,
        const uint8_t *peer_public,size_t peer_length,uint8_t *output,size_t output_length)
{
    const uint8_t *prime=NULL;
    size_t prime_length=0;
    if((private_key==NULL) || (private_length==0) || (private_length>64)
            || (peer_public==NULL) || (output==NULL) || !htls_dh_group_prime(group,&prime,&prime_length)
            || (prime_length!=output_length)
            || !htls_dh_peer_public_valid(peer_public,peer_length,prime,prime_length))
    {
        return false;
    }
    htls_context_t *context=(htls_context_t *)hmalloc(sizeof(htls_context_t));
    if(context==NULL)
    {
        return false;
    }
    memset(context,0,sizeof(*context));
    bool ok=htls_dh_setup(context,group);
    if(ok && (context->dh_state!=NULL))
    {
        memcpy(context->dh_state->private_key,private_key,private_length);
        context->dh_state->private_key_length=private_length;
        memcpy(context->dh_state->peer_public,peer_public,peer_length);
        context->dh_state->peer_public_length=peer_length;
        ok=htls_dh_compute_secret(context);
        if(ok)
        {
            size_t secret_length=context->dh_state->secret_length;
            if(secret_length>prime_length)
            {
                ok=false;
            }
            else
            {
                memset(output,0,output_length);
                if(secret_length>0)
                {
                    memcpy(output+output_length-secret_length,context->dh_state->htls_tls_secret,secret_length);
                }
            }
        }
    }
    if(context->dh_state!=NULL)
    {
        htls_secure_zero(context->dh_state,sizeof(*context->dh_state));
        hfree(context->dh_state);
    }
    htls_secure_zero(context,sizeof(*context));
    hfree(context);
    return ok;
}
bool htls_internal_test_static_dh_shared_secret(const uint8_t *prime,size_t prime_length,
        const uint8_t *generator,size_t generator_length,
        const uint8_t *private_key,size_t private_length,
        const uint8_t *peer_public,size_t peer_public_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((prime==NULL) || (generator==NULL) || (private_key==NULL) || (peer_public==NULL)
            || (output==NULL) || (output_length==NULL) || (private_length==0) || (private_length>1024)
            || (peer_public_length==0) || (peer_public_length>1024)
            || !htls_dh_peer_public_valid(generator,generator_length,prime,prime_length)
            || !htls_dh_peer_public_valid(peer_public,peer_public_length,prime,prime_length))
    {
        return false;
    }
    uint8_t secret[1024];
    if(prime_length>sizeof(secret)
            || !htls_dh_mod_pow(prime,prime_length,peer_public,peer_public_length,
                                private_key,private_length,secret))
    {
        htls_secure_zero(secret,sizeof(secret));
        return false;
    }
    size_t trimmed=htls_dh_secret_trim(secret,prime_length);
    if((trimmed==0) || (trimmed>output_capacity))
    {
        htls_secure_zero(secret,sizeof(secret));
        return false;
    }
    memcpy(output,secret,trimmed);
    *output_length=trimmed;
    htls_secure_zero(secret,sizeof(secret));
    return true;
}
#endif

static bool htls_psk_build_premaster(htls_context_t *context,const uint8_t *other_secret,size_t other_length)
{
    if(context->dh_state==NULL)
    {
        context->dh_state=(htls_dh_state_t *)hmalloc(sizeof(htls_dh_state_t));
        if(context->dh_state==NULL)
        {
            return false;
        }
        memset(context->dh_state,0,sizeof(*context->dh_state));
    }
    const uint8_t *psk=context->dh_state->psk;
    size_t psk_length=context->dh_state->psk_length;
    if((psk==NULL) || (psk_length==0))
    {
        psk=context->htls_tls_config.psk;
        psk_length=context->htls_tls_config.psk_length;
    }
    if((psk==NULL) || (psk_length==0) || (psk_length>128))
    {
        return false;
    }
    size_t other_size=(other_secret!=NULL)?other_length:psk_length;
    if((other_size>1024) || ((4+other_size+psk_length)>sizeof(context->dh_state->htls_tls_secret)))
    {
        return false;
    }
    uint8_t *output=context->dh_state->htls_tls_secret;
    size_t offset=0;
    output[offset++]=(uint8_t)(other_size>>8);
    output[offset++]=(uint8_t)other_size;
    if(other_secret!=NULL)
    {
        memcpy(output+offset,other_secret,other_size);
    }
    else
    {
        memset(output+offset,0,other_size);
    }
    offset+=other_size;
    output[offset++]=(uint8_t)(psk_length>>8);
    output[offset++]=(uint8_t)psk_length;
    memcpy(output+offset,psk,psk_length);
    offset+=psk_length;
    context->dh_state->secret_length=offset;
    return true;
}

static bool htls_derive_master_secret(htls_context_t *context)
{
    const uint8_t *premaster=context->premaster_secret;
    size_t premaster_length=context->premaster_length;
    bool ok=false;
    bool use_extended_master_secret=context->flags.use_extended_master_secret
                                   && (context->negotiated_version>=HTLS_VERSION_TLS10);
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DH_ANON)
                || htls_key_exchange_is_static_dh(context->suite_info->key_exchange)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK))
            && (context->dh_state!=NULL) && (context->dh_state->secret_length>0))
    {
        premaster=context->dh_state->htls_tls_secret;
        premaster_length=context->dh_state->secret_length;
    }
    if(premaster_length==0)
    {
        premaster_length=48;
    }
    if(use_extended_master_secret)
    {
        uint8_t session_hash[48];
        size_t session_hash_length=0;
        if(context->negotiated_version<=HTLS_VERSION_TLS11)
        {
            /* TLS1.0/1.1的EMS会话哈希为MD5与SHA1的拼接。 */
            if(!htls_transcript_hash_md5_sha1(context,session_hash))
            {
                return false;
            }
            session_hash_length=36;
        }
        else if(!htls_transcript_hash(context,session_hash,&session_hash_length))
        {
            return false;
        }
        ok=htls_prf(context->prf_hash,premaster,premaster_length,"extended master secret",session_hash,session_hash_length,NULL,0,context->master_secret,sizeof(context->master_secret));
    }
    else
    {
        ok=htls_prf(context->prf_hash,premaster,premaster_length,"master secret",context->client_random,sizeof(context->client_random),context->server_random,sizeof(context->server_random),context->master_secret,sizeof(context->master_secret));
    }
    return ok;
}

static bool htls_derive_keys(htls_context_t *context)
{
    uint8_t key_block[2*HTLS_MAX_HASH_LENGTH+2*HTLS_MAX_KEY+24];
    size_t key_block_length=2*context->mac_key_length+2*context->enc_key_length+2*context->fixed_iv_length;
    if(key_block_length > sizeof(key_block))
    {
        return false;
    }
    if(!htls_prf(context->prf_hash,context->master_secret,sizeof(context->master_secret),"key expansion",context->server_random,sizeof(context->server_random),context->client_random,sizeof(context->client_random),key_block,key_block_length))
    {
        htls_secure_zero(key_block,sizeof(key_block));
        return false;
    }
    if((context->htls_tls_protection.cbc.is_aria || context->htls_tls_protection.cbc.is_camellia
            || context->htls_tls_protection.cbc.is_seed || context->htls_tls_protection.cbc.is_idea)
            && (context->htls_tls_protection.cbc.keys.dynamic_keys!=NULL))
    {
        htls_secure_zero(context->htls_tls_protection.cbc.keys.dynamic_keys,sizeof(htls_block_cipher_keys_t));
        hfree(context->htls_tls_protection.cbc.keys.dynamic_keys);
        context->htls_tls_protection.cbc.keys.dynamic_keys=NULL;
    }
    memset(&context->htls_tls_protection,0,sizeof(context->htls_tls_protection));
    memset(context->read_mac_key,0,sizeof(context->read_mac_key));
    memset(context->write_mac_key,0,sizeof(context->write_mac_key));
    memset(context->read_enc_key,0,sizeof(context->read_enc_key));
    memset(context->write_enc_key,0,sizeof(context->write_enc_key));
    memset(context->read_iv,0,sizeof(context->read_iv));
    memset(context->write_iv,0,sizeof(context->write_iv));

    size_t offset=0;
    memcpy(context->read_mac_key,key_block+offset,context->mac_key_length);
    offset+=context->mac_key_length;
    memcpy(context->write_mac_key,key_block+offset,context->mac_key_length);
    offset+=context->mac_key_length;
    memcpy(context->read_enc_key,key_block+offset,context->enc_key_length);
    offset+=context->enc_key_length;
    memcpy(context->write_enc_key,key_block+offset,context->enc_key_length);
    offset+=context->enc_key_length;
    memcpy(context->read_iv,key_block+offset,context->fixed_iv_length);
    offset+=context->fixed_iv_length;
    memcpy(context->write_iv,key_block+offset,context->fixed_iv_length);

    if(context->htls_tls_role==HTLS_ROLE_CLIENT)
    {
        uint8_t temp[HTLS_MAX_HASH_LENGTH];
        memcpy(temp,context->read_mac_key,context->mac_key_length);
        memcpy(context->read_mac_key,context->write_mac_key,context->mac_key_length);
        memcpy(context->write_mac_key,temp,context->mac_key_length);
        memcpy(temp,context->read_enc_key,context->enc_key_length);
        memcpy(context->read_enc_key,context->write_enc_key,context->enc_key_length);
        memcpy(context->write_enc_key,temp,context->enc_key_length);
        uint8_t iv_temp[16];
        memcpy(iv_temp,context->read_iv,context->fixed_iv_length);
        memcpy(context->read_iv,context->write_iv,context->fixed_iv_length);
        memcpy(context->write_iv,iv_temp,context->fixed_iv_length);
    }

    if((context->suite_info!=NULL) && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_CNT_IMIT))
    {
        uint8_t zero_iv[8]={0};
        if(!hgost28147_cnt_init(&context->gost_read_cnt,context->read_enc_key,context->read_iv)
                || !hgost28147_cnt_init(&context->gost_write_cnt,context->write_enc_key,context->write_iv)
                || !hgost28147_imit_init(&context->gost_read_imit,context->read_mac_key,zero_iv)
                || !hgost28147_imit_init(&context->gost_write_imit,context->write_mac_key,zero_iv))
        {
            htls_secure_zero(key_block,sizeof(key_block));
            return false;
        }
        context->gost_record_state_flags=1;
    }
    else
    {
        context->gost_record_state_flags=0;
        htls_secure_zero(&context->gost_read_cnt,sizeof(context->gost_read_cnt));
        htls_secure_zero(&context->gost_write_cnt,sizeof(context->gost_write_cnt));
        htls_secure_zero(&context->gost_read_imit,sizeof(context->gost_read_imit));
        htls_secure_zero(&context->gost_write_imit,sizeof(context->gost_write_imit));
    }

    if(context->suite_info!=NULL)
    {
        if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CBC)
        {
            context->htls_tls_protection.cbc.is_aria=false;
            context->htls_tls_protection.cbc.is_camellia=false;
            context->htls_tls_protection.cbc.is_seed=false;
            context->htls_tls_protection.cbc.is_idea=false;
            uint16_t sid=context->suite_info->htls_tls_identifier;
            bool is_seed=(sid==HTLS_CIPHER_RSA_SEED_CBC_SHA)||(sid==HTLS_CIPHER_DHE_RSA_SEED_CBC_SHA)
                         ||(sid==HTLS_CIPHER_DHE_DSS_SEED_CBC_SHA)||(sid==HTLS_CIPHER_DH_ANON_SEED_CBC_SHA)
                         ||(sid==HTLS_CIPHER_DH_RSA_SEED_CBC_SHA)||(sid==HTLS_CIPHER_DH_DSS_SEED_CBC_SHA);
            bool is_idea=(sid==HTLS_CIPHER_RSA_IDEA_CBC_SHA);
            bool is_aria=(sid==HTLS_CIPHER_RSA_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_RSA_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_DHE_RSA_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DHE_RSA_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_DHE_DSS_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DHE_DSS_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_DH_ANON_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DH_ANON_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_ECDH_ECDSA_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDH_ECDSA_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_ECDH_RSA_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDH_RSA_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_PSK_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_PSK_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_DHE_PSK_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DHE_PSK_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_RSA_PSK_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_RSA_PSK_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_ECDHE_PSK_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDHE_PSK_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_ECDHE_RSA_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDHE_RSA_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_ECDHE_ECDSA_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDHE_ECDSA_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_DH_DSS_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DH_DSS_ARIA_256_CBC_SHA384)
                         ||(sid==HTLS_CIPHER_DH_RSA_ARIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DH_RSA_ARIA_256_CBC_SHA384);
            bool is_camellia=(sid==HTLS_CIPHER_RSA_CAMELLIA_128_CBC_SHA)||(sid==HTLS_CIPHER_RSA_CAMELLIA_256_CBC_SHA)
                             ||(sid==HTLS_CIPHER_DHE_RSA_CAMELLIA_128_CBC_SHA)||(sid==HTLS_CIPHER_DHE_RSA_CAMELLIA_256_CBC_SHA)
                             ||(sid==HTLS_CIPHER_ECDHE_RSA_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDHE_RSA_CAMELLIA_256_CBC_SHA256)
                             ||(sid==HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_256_CBC_SHA256)
                             ||(sid==HTLS_CIPHER_RSA_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_RSA_CAMELLIA_256_CBC_SHA256)
                             ||(sid==HTLS_CIPHER_DHE_RSA_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DHE_RSA_CAMELLIA_256_CBC_SHA256)
                             ||(sid==HTLS_CIPHER_PSK_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_PSK_CAMELLIA_256_CBC_SHA384)
                             ||(sid==HTLS_CIPHER_DHE_PSK_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DHE_PSK_CAMELLIA_256_CBC_SHA384)
                             ||(sid==HTLS_CIPHER_RSA_PSK_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_RSA_PSK_CAMELLIA_256_CBC_SHA384)
                             ||(sid==HTLS_CIPHER_ECDHE_PSK_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_ECDHE_PSK_CAMELLIA_256_CBC_SHA384)
                             ||(sid==HTLS_CIPHER_DHE_DSS_CAMELLIA_128_CBC_SHA)||(sid==HTLS_CIPHER_DHE_DSS_CAMELLIA_256_CBC_SHA)
                             ||(sid==HTLS_CIPHER_DH_ANON_CAMELLIA_128_CBC_SHA)||(sid==HTLS_CIPHER_DH_ANON_CAMELLIA_256_CBC_SHA)
                             ||(sid==HTLS_CIPHER_DHE_DSS_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DHE_DSS_CAMELLIA_256_CBC_SHA256)
                             ||(sid==HTLS_CIPHER_DH_ANON_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DH_ANON_CAMELLIA_256_CBC_SHA256)
                             ||(sid==HTLS_CIPHER_DH_RSA_CAMELLIA_128_CBC_SHA)||(sid==HTLS_CIPHER_DH_RSA_CAMELLIA_256_CBC_SHA)
                             ||(sid==HTLS_CIPHER_DH_DSS_CAMELLIA_128_CBC_SHA)||(sid==HTLS_CIPHER_DH_DSS_CAMELLIA_256_CBC_SHA)
                             ||(sid==HTLS_CIPHER_DH_RSA_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DH_RSA_CAMELLIA_256_CBC_SHA256)
                             ||(sid==HTLS_CIPHER_DH_DSS_CAMELLIA_128_CBC_SHA256)||(sid==HTLS_CIPHER_DH_DSS_CAMELLIA_256_CBC_SHA256);
            if(is_aria)
            {
                context->htls_tls_protection.cbc.block_size=16;
                context->htls_tls_protection.cbc.is_des3=false;
                context->htls_tls_protection.cbc.is_sm4=false;
                context->htls_tls_protection.cbc.is_aria=true;
                if(context->htls_tls_protection.cbc.keys.dynamic_keys==NULL)
                {
                    context->htls_tls_protection.cbc.keys.dynamic_keys=hmalloc(sizeof(htls_block_cipher_keys_t));
                }
                htls_block_cipher_keys_t *aria_keys=(htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys;
                if((aria_keys==NULL)
                        || !haria_set_key(&aria_keys->schedule.aria.read,context->read_enc_key,context->enc_key_length)
                        || !haria_set_key(&aria_keys->schedule.aria.write,context->write_enc_key,context->enc_key_length))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else if(is_camellia)
            {
                context->htls_tls_protection.cbc.block_size=16;
                context->htls_tls_protection.cbc.is_des3=false;
                context->htls_tls_protection.cbc.is_sm4=false;
                context->htls_tls_protection.cbc.is_camellia=true;
                if(context->htls_tls_protection.cbc.keys.dynamic_keys==NULL)
                {
                    context->htls_tls_protection.cbc.keys.dynamic_keys=hmalloc(sizeof(htls_block_cipher_keys_t));
                }
                htls_block_cipher_keys_t *camellia_keys=(htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys;
                if((camellia_keys==NULL)
                        || !hcamellia_set_key(&camellia_keys->schedule.camellia.read,context->read_enc_key,context->enc_key_length)
                        || !hcamellia_set_key(&camellia_keys->schedule.camellia.write,context->write_enc_key,context->enc_key_length))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else if(is_seed)
            {
                context->htls_tls_protection.cbc.block_size=16;
                context->htls_tls_protection.cbc.is_des3=false;
                context->htls_tls_protection.cbc.is_sm4=false;
                context->htls_tls_protection.cbc.is_seed=true;
                if(context->htls_tls_protection.cbc.keys.dynamic_keys==NULL)
                {
                    context->htls_tls_protection.cbc.keys.dynamic_keys=hmalloc(sizeof(htls_block_cipher_keys_t));
                }
                htls_block_cipher_keys_t *seed_keys=(htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys;
                if((seed_keys==NULL)
                        || (hseed_set_key(context->read_enc_key,&seed_keys->schedule.seed.read)!=0)
                        || (hseed_set_key(context->write_enc_key,&seed_keys->schedule.seed.write)!=0))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else if(is_idea)
            {
                context->htls_tls_protection.cbc.block_size=8;
                context->htls_tls_protection.cbc.is_des3=false;
                context->htls_tls_protection.cbc.is_sm4=false;
                context->htls_tls_protection.cbc.is_idea=true;
                if(context->htls_tls_protection.cbc.keys.dynamic_keys==NULL)
                {
                    context->htls_tls_protection.cbc.keys.dynamic_keys=hmalloc(sizeof(htls_block_cipher_keys_t));
                }
                htls_block_cipher_keys_t *idea_keys=(htls_block_cipher_keys_t *)context->htls_tls_protection.cbc.keys.dynamic_keys;
                if((idea_keys==NULL)
                        || (hidea_set_key(context->read_enc_key,&idea_keys->schedule.idea.read)!=0)
                        || (hidea_set_key(context->write_enc_key,&idea_keys->schedule.idea.write)!=0))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else if(context->suite_info->mac_hash==HTLS_MAC_SM3)
            {
                context->htls_tls_protection.cbc.block_size=16;
                context->htls_tls_protection.cbc.is_des3=false;
                context->htls_tls_protection.cbc.is_sm4=true;
                if((hsm4_set_decrypt_key(context->read_enc_key,&context->htls_tls_protection.cbc.keys.symmetric.read_sm4)!=0)
                        || (hsm4_set_encrypt_key(context->write_enc_key,&context->htls_tls_protection.cbc.keys.symmetric.write_sm4)!=0))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else if(context->enc_key_length==24)
            {
                context->htls_tls_protection.cbc.block_size=8;
                context->htls_tls_protection.cbc.is_des3=true;
                context->htls_tls_protection.cbc.is_sm4=false;
                if(context->read_des3==NULL)
                {
                    context->read_des3=(hdes3_key_t *)hmalloc(sizeof(hdes3_key_t));
                }
                if(context->write_des3==NULL)
                {
                    context->write_des3=(hdes3_key_t *)hmalloc(sizeof(hdes3_key_t));
                }
                if((context->read_des3==NULL) || (context->write_des3==NULL))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
                memset(context->read_des3,0,sizeof(hdes3_key_t));
                memset(context->write_des3,0,sizeof(hdes3_key_t));
                if((hdes3_set_key_ede(context->read_enc_key,context->read_des3)!=0)
                        || (hdes3_set_key_ede(context->write_enc_key,context->write_des3)!=0))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else
            {
                context->htls_tls_protection.cbc.block_size=16;
                context->htls_tls_protection.cbc.is_des3=false;
                context->htls_tls_protection.cbc.is_sm4=false;
                if(haes_set_decrypt_key(context->read_enc_key,(int)(context->enc_key_length*8),&context->htls_tls_protection.cbc.keys.symmetric.read_aes)!=0)
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
                if(haes_set_encrypt_key(context->write_enc_key,(int)(context->enc_key_length*8),&context->htls_tls_protection.cbc.keys.symmetric.write_aes)!=0)
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_RC4)
        {
            hrc4_set_key(&context->htls_tls_protection.rc4.htls_tls_read,context->read_enc_key,context->enc_key_length);
            hrc4_set_key(&context->htls_tls_protection.rc4.htls_tls_write,context->write_enc_key,context->enc_key_length);
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM)
        {
            uint16_t sid=context->suite_info->htls_tls_identifier;
            bool is_aria=(sid==HTLS_CIPHER_DHE_RSA_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DHE_RSA_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_RSA_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_RSA_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_ECDHE_ECDSA_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_ECDHE_ECDSA_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_ECDHE_RSA_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_ECDHE_RSA_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_PSK_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_PSK_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_DHE_PSK_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DHE_PSK_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_RSA_PSK_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_RSA_PSK_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_DHE_DSS_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DHE_DSS_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_DH_RSA_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DH_RSA_ARIA_256_GCM_SHA384)
                         ||(sid==HTLS_CIPHER_DH_DSS_ARIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DH_DSS_ARIA_256_GCM_SHA384);
            bool is_camellia=(sid==HTLS_CIPHER_RSA_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_RSA_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_DHE_RSA_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DHE_RSA_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_DHE_DSS_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DHE_DSS_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_DH_ANON_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DH_ANON_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_ECDH_ECDSA_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_ECDH_ECDSA_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_ECDHE_RSA_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_ECDHE_RSA_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_ECDH_RSA_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_ECDH_RSA_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_PSK_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_PSK_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_DHE_PSK_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DHE_PSK_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_RSA_PSK_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_RSA_PSK_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_DH_RSA_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DH_RSA_CAMELLIA_256_GCM_SHA384)
                             ||(sid==HTLS_CIPHER_DH_DSS_CAMELLIA_128_GCM_SHA256)||(sid==HTLS_CIPHER_DH_DSS_CAMELLIA_256_GCM_SHA384);
            if(is_aria)
            {
                context->htls_tls_protection.gcm.read_is_aria=true;
                context->htls_tls_protection.gcm.write_is_aria=true;
                if((haria_gcm_set_key(&context->htls_tls_protection.gcm.aria_read,context->read_enc_key,context->enc_key_length)!=0)
                        || (haria_gcm_set_key(&context->htls_tls_protection.gcm.aria_write,context->write_enc_key,context->enc_key_length)!=0))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else if(is_camellia)
            {
                context->htls_tls_protection.gcm.read_is_camellia=true;
                context->htls_tls_protection.gcm.write_is_camellia=true;
                if((hcamellia_gcm_set_key(&context->htls_tls_protection.gcm.camellia_read,context->read_enc_key,context->enc_key_length)!=0)
                        || (hcamellia_gcm_set_key(&context->htls_tls_protection.gcm.camellia_write,context->write_enc_key,context->enc_key_length)!=0))
                {
                    htls_secure_zero(key_block,sizeof(key_block));
                    return false;
                }
            }
            else if(haes_gcm_set_key(&context->htls_tls_protection.gcm.htls_tls_read,context->read_enc_key,(int)(context->enc_key_length*8))!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
            else if(haes_gcm_set_key(&context->htls_tls_protection.gcm.htls_tls_write,context->write_enc_key,(int)(context->enc_key_length*8))!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
        }
        else if(context->suite_info->htls_tls_protection==HTLS_PROTECTION_CCM)
        {
            if(hccm_set_key(&context->htls_tls_protection.ccm.htls_tls_read,context->read_enc_key,(int)(context->enc_key_length*8),context->tag_length)!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
            if(hccm_set_key(&context->htls_tls_protection.ccm.htls_tls_write,context->write_enc_key,(int)(context->enc_key_length*8),context->tag_length)!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
        }
    }
    htls_secure_zero(key_block,sizeof(key_block));
    htls_keylog(context,"CLIENT_RANDOM",context->master_secret,sizeof(context->master_secret));
    return true;
}


static void htls_reneg_snapshot(htls_context_t *context,htls_reneg_key_spec_t *spec)
{
    memset(spec,0,sizeof(*spec));
    memcpy(spec->read_mac_key,context->read_mac_key,sizeof(spec->read_mac_key));
    memcpy(spec->write_mac_key,context->write_mac_key,sizeof(spec->write_mac_key));
    memcpy(spec->read_enc_key,context->read_enc_key,sizeof(spec->read_enc_key));
    memcpy(spec->write_enc_key,context->write_enc_key,sizeof(spec->write_enc_key));
    memcpy(spec->read_iv,context->read_iv,sizeof(spec->read_iv));
    memcpy(spec->write_iv,context->write_iv,sizeof(spec->write_iv));
    memcpy(&spec->protection,&context->htls_tls_protection,sizeof(spec->protection));
    spec->read_sequence=context->read_sequence;
    spec->write_sequence=context->write_sequence;
}

static void htls_reneg_compose(htls_context_t *context)
{
    htls_renegotiation_keys_t *keys=context->renegotiation_keys;
    if(keys==NULL)
    {
        return;
    }
    const htls_reneg_key_spec_t *read_spec=keys->read_switched?&keys->new_spec:&keys->old_spec;
    const htls_reneg_key_spec_t *write_spec=keys->write_switched?&keys->new_spec:&keys->old_spec;
    memcpy(context->read_mac_key,read_spec->read_mac_key,sizeof(context->read_mac_key));
    memcpy(context->write_mac_key,write_spec->write_mac_key,sizeof(context->write_mac_key));
    memcpy(context->read_enc_key,read_spec->read_enc_key,sizeof(context->read_enc_key));
    memcpy(context->write_enc_key,write_spec->write_enc_key,sizeof(context->write_enc_key));
    memcpy(context->read_iv,read_spec->read_iv,sizeof(read_spec->read_iv));
    memcpy(context->write_iv,write_spec->write_iv,sizeof(write_spec->write_iv));
    memset(&context->htls_tls_protection,0,sizeof(context->htls_tls_protection));
    if(context->suite_info!=NULL)
    {
        switch(context->suite_info->htls_tls_protection)
        {
        case HTLS_PROTECTION_GCM:
            context->htls_tls_protection.gcm.htls_tls_read=read_spec->protection.gcm.htls_tls_read;
            context->htls_tls_protection.gcm.htls_tls_write=write_spec->protection.gcm.htls_tls_write;
            context->htls_tls_protection.gcm.aria_read=read_spec->protection.gcm.aria_read;
            context->htls_tls_protection.gcm.aria_write=write_spec->protection.gcm.aria_write;
            context->htls_tls_protection.gcm.read_is_aria=read_spec->protection.gcm.read_is_aria;
            context->htls_tls_protection.gcm.write_is_aria=write_spec->protection.gcm.write_is_aria;
            context->htls_tls_protection.gcm.camellia_read=read_spec->protection.gcm.camellia_read;
            context->htls_tls_protection.gcm.camellia_write=write_spec->protection.gcm.camellia_write;
            context->htls_tls_protection.gcm.read_is_camellia=read_spec->protection.gcm.read_is_camellia;
            context->htls_tls_protection.gcm.write_is_camellia=write_spec->protection.gcm.write_is_camellia;
            break;
        case HTLS_PROTECTION_CCM:
            context->htls_tls_protection.ccm.htls_tls_read=read_spec->protection.ccm.htls_tls_read;
            context->htls_tls_protection.ccm.htls_tls_write=write_spec->protection.ccm.htls_tls_write;
            break;
        default:
            /* ChaCha20-Poly1305直接使用原始密钥；CBC/RC4不允许重协商。 */
            break;
        }
    }
    context->read_sequence=read_spec->read_sequence;
    context->write_sequence=write_spec->write_sequence;
}

bool htls_renegotiation_suite_supported(const htls_context_t *context)
{
    if((context==NULL) || (context->suite_info==NULL))
    {
        return false;
    }
    switch(context->suite_info->htls_tls_protection)
    {
    case HTLS_PROTECTION_GCM:
    case HTLS_PROTECTION_CCM:
    case HTLS_PROTECTION_CHACHA20_POLY1305:
        return true;
    default:
        return false;
    }
}

bool htls_renegotiation_begin(htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if(context->renegotiation_keys!=NULL)
    {
        return true;
    }
    htls_renegotiation_keys_t *keys=(htls_renegotiation_keys_t *)hmalloc(sizeof(*keys));
    if(keys==NULL)
    {
        return false;
    }
    memset(keys,0,sizeof(*keys));
    context->renegotiation_keys=keys;
    return true;
}

void htls_renegotiation_free(htls_context_t *context)
{
    if((context==NULL) || (context->renegotiation_keys==NULL))
    {
        return;
    }
    htls_secure_zero(context->renegotiation_keys,sizeof(*context->renegotiation_keys));
    hfree(context->renegotiation_keys);
    context->renegotiation_keys=NULL;
}

bool htls_renegotiation_prepare(htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if(!htls_renegotiation_begin(context))
    {
        return false;
    }
    memset(context->renegotiation_keys,0,sizeof(*context->renegotiation_keys));
    context->flags.reneg_read_switched=false;
    context->flags.reneg_write_switched=false;
    context->flags.peer_change_cipher_spec=false;
    context->flags.sent_change_cipher_spec=false;
    return htls_transcript_reset(context);
}

bool htls_renegotiation_derive_keys(htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if(!context->flags.renegotiating)
    {
        return htls_derive_keys(context);
    }
    htls_renegotiation_keys_t *keys=context->renegotiation_keys;
    if(keys==NULL)
    {
        return false;
    }
    htls_reneg_snapshot(context,&keys->old_spec);
    if(!htls_derive_keys(context))
    {
        return false;
    }
    htls_reneg_snapshot(context,&keys->new_spec);
    keys->have_new=true;
    keys->read_switched=false;
    keys->write_switched=false;
    /* 推导后立即恢复旧密钥；CCS发送/接收时再分别切换到新密钥。 */
    htls_reneg_compose(context);
    return true;
}

void htls_renegotiation_switch_read(htls_context_t *context)
{
    htls_renegotiation_keys_t *keys=(context!=NULL)?context->renegotiation_keys:NULL;
    if((keys==NULL) || !keys->have_new || keys->read_switched)
    {
        return;
    }
    keys->old_spec.read_sequence=context->read_sequence;
    keys->read_switched=true;
    uint64_t write_sequence=context->write_sequence;
    bool write_switched=keys->write_switched;
    htls_reneg_compose(context);
    if(write_switched)
    {
        /* compose会按快照写入另一方向的旧序列，已切换方向保留当前序列。 */
        context->write_sequence=write_sequence;
    }
    context->read_sequence=0;
    context->flags.reneg_read_switched=true;
}

void htls_renegotiation_switch_write(htls_context_t *context)
{
    htls_renegotiation_keys_t *keys=(context!=NULL)?context->renegotiation_keys:NULL;
    if((keys==NULL) || !keys->have_new || keys->write_switched)
    {
        return;
    }
    keys->old_spec.write_sequence=context->write_sequence;
    keys->write_switched=true;
    uint64_t read_sequence=context->read_sequence;
    bool read_switched=keys->read_switched;
    htls_reneg_compose(context);
    if(read_switched)
    {
        context->read_sequence=read_sequence;
    }
    context->write_sequence=0;
    context->flags.reneg_write_switched=true;
}



static uint16_t htls_ec_named_curve_from_config(htls_ec_curve_t curve)
{
    switch(curve)
    {
    case HTLS_EC_CURVE_P256:
        return HTLS_NAMED_CURVE_SECP256R1;
    case HTLS_EC_CURVE_P384:
        return HTLS_NAMED_CURVE_SECP384R1;
    case HTLS_EC_CURVE_P521:
        return HTLS_NAMED_CURVE_SECP521R1;
    case HTLS_EC_CURVE_P224:
        return HTLS_NAMED_CURVE_SECP224R1;
    case HTLS_EC_CURVE_SECP256K1:
        return HTLS_NAMED_CURVE_SECP256K1;
    case HTLS_EC_CURVE_BRAINPOOL_P256R1:
        return HTLS_NAMED_CURVE_BRAINPOOLP256R1;
    case HTLS_EC_CURVE_BRAINPOOL_P384R1:
        return HTLS_NAMED_CURVE_BRAINPOOLP384R1;
    case HTLS_EC_CURVE_BRAINPOOL_P512R1:
        return HTLS_NAMED_CURVE_BRAINPOOLP512R1;
    default:
        break;
    }
    return 0;
}

static size_t htls_ec_field_bytes(uint16_t named_curve)
{
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        return 28;
    case HTLS_NAMED_CURVE_SECP256K1:
    case HTLS_NAMED_CURVE_SECP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        return 32;
    case HTLS_NAMED_CURVE_SECP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        return 48;
    case HTLS_NAMED_CURVE_SECP521R1:
        return 66;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        return 64;
    case HTLS_NAMED_CURVE_X25519:
        return 32;
    case HTLS_NAMED_CURVE_X448:
        return 56;
    default:
        break;
    }
    return 0;
}

static bool htls_ec_public_compress(uint16_t named_curve,const uint8_t *point,size_t point_length,uint8_t *compressed,size_t *compressed_length)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if(field_bytes==0)
    {
        return false;
    }
    if((named_curve==HTLS_NAMED_CURVE_X25519) || (named_curve==HTLS_NAMED_CURVE_X448))
    {
        if(point_length!=field_bytes)
        {
            return false;
        }
        memcpy(compressed,point,field_bytes);
        *compressed_length=field_bytes;
        return true;
    }
    if((point_length==field_bytes+1) && ((point[0]==0x02) || (point[0]==0x03)))
    {
        memcpy(compressed,point,field_bytes+1);
        *compressed_length=field_bytes+1;
        return true;
    }
    if((point_length==1+2*field_bytes) && (point[0]==0x04))
    {
        compressed[0]=(uint8_t)(0x02|(point[point_length-1]&0x01));
        memcpy(compressed+1,point+1,field_bytes);
        *compressed_length=field_bytes+1;
        return true;
    }
    return false;
}

static bool htls_ec_public_uncompress(uint16_t named_curve,const uint8_t *compressed,size_t compressed_length,uint8_t *point,size_t *point_length)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if(field_bytes==0)
    {
        return false;
    }
    if((named_curve==HTLS_NAMED_CURVE_X25519) || (named_curve==HTLS_NAMED_CURVE_X448))
    {
        if(compressed_length!=field_bytes)
        {
            return false;
        }
        memcpy(point,compressed,field_bytes);
        *point_length=field_bytes;
        return true;
    }
    if((compressed_length!=field_bytes+1) || ((compressed[0]!=0x02) && (compressed[0]!=0x03)))
    {
        return false;
    }
    uint8_t uncompressed[132];
    int result=0;
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        result=hecdsa224_public_key_decompress(&hecdsa224_curve_secp224r1,compressed,uncompressed);
        break;
    case HTLS_NAMED_CURVE_SECP256R1:
        result=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256r1,compressed,uncompressed);
        break;
    case HTLS_NAMED_CURVE_SECP384R1:
        result=hecdsa384_public_key_decompress(&hecdsa384_curve_secp384r1,compressed,uncompressed);
        break;
    case HTLS_NAMED_CURVE_SECP521R1:
        result=hecdsa521_public_key_decompress(&hecdsa521_curve_secp521r1,compressed,uncompressed);
        break;
    case HTLS_NAMED_CURVE_SECP256K1:
        result=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256k1,compressed,uncompressed);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        result=hecdsa256_public_key_decompress(&hecdsa256_curve_brainpoolP256r1,compressed,uncompressed);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        result=hecdsa384_public_key_decompress(&hecdsa384_curve_brainpoolP384r1,compressed,uncompressed);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        result=hecdsa512_public_key_decompress(&hecdsa512_curve_brainpoolP512r1,compressed,uncompressed);
        break;
    default:
        break;
    }
    if(!result)
    {
        return false;
    }
    point[0]=0x04;
    memcpy(point+1,uncompressed,2*field_bytes);
    *point_length=1+2*field_bytes;
    return true;
}

/*
 * 校验EC公钥点：解压成功即证明该点满足曲线方程，且x坐标在域内。
 * 对未压缩点还要求解压结果与输入完全一致，避免接受y坐标错误的点。
 */
static bool htls_ec_public_validate(uint16_t named_curve,const uint8_t *point,size_t point_length)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if((field_bytes==0) || (point==NULL))
    {
        return false;
    }
    if((named_curve==HTLS_NAMED_CURVE_X25519) || (named_curve==HTLS_NAMED_CURVE_X448))
    {
        return point_length==field_bytes;
    }
    uint8_t compressed[67];
    size_t compressed_length=0;
    if(!htls_ec_public_compress(named_curve,point,point_length,compressed,&compressed_length))
    {
        return false;
    }
    uint8_t uncompressed[133];
    size_t uncompressed_length=0;
    if(!htls_ec_public_uncompress(named_curve,compressed,compressed_length,uncompressed,&uncompressed_length))
    {
        return false;
    }
    if(point_length==(1+2*field_bytes))
    {
        return (uncompressed_length==point_length) && htls_ct_equal(uncompressed,point,point_length);
    }
    return true;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_ec_public_key_valid(uint16_t named_curve,const uint8_t *point,size_t point_length)
{
    return htls_ec_public_validate(named_curve,point,point_length);
}
#endif

/* 由定长大端私钥导出压缩公钥（静态ECDH用于校验配置私钥与证书匹配）。 */
static bool htls_ec_public_from_private(uint16_t named_curve,const uint8_t *private_key,size_t private_key_length,uint8_t *compressed_public,size_t *compressed_length)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if((field_bytes==0) || (private_key==NULL) || (private_key_length!=field_bytes))
    {
        return false;
    }
    uint8_t public_key[67];
    int result=0;
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        result=hecdsa224_public_key_from_private(&hecdsa224_curve_secp224r1,public_key,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP256R1:
        result=hecdsa256_public_key_from_private(&hecdsa256_curve_secp256r1,public_key,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP384R1:
        result=hecdsa384_public_key_from_private(&hecdsa384_curve_secp384r1,public_key,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP521R1:
        result=hecdsa521_public_key_from_private(&hecdsa521_curve_secp521r1,public_key,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP256K1:
        result=hecdsa256_public_key_from_private(&hecdsa256_curve_secp256k1,public_key,private_key);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        result=hecdsa256_public_key_from_private(&hecdsa256_curve_brainpoolP256r1,public_key,private_key);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        result=hecdsa384_public_key_from_private(&hecdsa384_curve_brainpoolP384r1,public_key,private_key);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        result=hecdsa512_public_key_from_private(&hecdsa512_curve_brainpoolP512r1,public_key,private_key);
        break;
    default:
        break;
    }
    if(!result)
    {
        htls_secure_zero(public_key,sizeof(public_key));
        return false;
    }
    /* hecdsa*_public_key_from_private输出已压缩点：前缀(0x02/0x03)||x。 */
    size_t public_key_length=field_bytes+1;
    if(public_key_length>sizeof(public_key))
    {
        htls_secure_zero(public_key,sizeof(public_key));
        return false;
    }
    memcpy(compressed_public,public_key,public_key_length);
    *compressed_length=public_key_length;
    htls_secure_zero(public_key,sizeof(public_key));
    return true;
}

static bool htls_ec_keygen(uint16_t named_curve,uint8_t *compressed_public,uint8_t *private_key)
{
    if(named_curve==HTLS_NAMED_CURVE_X25519)
    {
        return hx25519_keygen(compressed_public,private_key);
    }
    if(named_curve==HTLS_NAMED_CURVE_X448)
    {
        return hx448_keygen(compressed_public,private_key);
    }
    int result=0;
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        result=hecdsa224_keygen(&hecdsa224_curve_secp224r1,compressed_public,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP256R1:
        result=hecdsa256_keygen(&hecdsa256_curve_secp256r1,compressed_public,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP384R1:
        result=hecdsa384_keygen(&hecdsa384_curve_secp384r1,compressed_public,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP521R1:
        result=hecdsa521_keygen(&hecdsa521_curve_secp521r1,compressed_public,private_key);
        break;
    case HTLS_NAMED_CURVE_SECP256K1:
        result=hecdsa256_keygen(&hecdsa256_curve_secp256k1,compressed_public,private_key);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        result=hecdsa256_keygen(&hecdsa256_curve_brainpoolP256r1,compressed_public,private_key);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        result=hecdsa384_keygen(&hecdsa384_curve_brainpoolP384r1,compressed_public,private_key);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        result=hecdsa512_keygen(&hecdsa512_curve_brainpoolP512r1,compressed_public,private_key);
        break;
    default:
        break;
    }
    return result!=0;
}

static bool htls_ec_shared_secret(uint16_t named_curve,const uint8_t *peer_compressed_public,const uint8_t *private_key,uint8_t *shared,size_t *shared_length)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if(field_bytes==0)
    {
        return false;
    }
    if((named_curve==HTLS_NAMED_CURVE_X25519) || (named_curve==HTLS_NAMED_CURVE_X448))
    {
        if(named_curve==HTLS_NAMED_CURVE_X25519)
        {
            hx25519_scalarmult(shared,private_key,peer_compressed_public);
        }
        else
        {
            hx448_scalarmult(shared,private_key,peer_compressed_public);
        }
        uint8_t nonzero=0;
        for(size_t i=0; i<field_bytes; i++)
        {
            nonzero|=shared[i];
        }
        if(nonzero==0)
        {
            htls_secure_zero(shared,field_bytes);
            return false;
        }
        *shared_length=field_bytes;
        return true;
    }
    uint8_t value[66];
    int result=0;
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        result=hecdsa224_ecdh256_keygen(&hecdsa224_curve_secp224r1,peer_compressed_public,private_key,value);
        break;
    case HTLS_NAMED_CURVE_SECP256R1:
        result=hecdsa256_ecdh256_keygen(&hecdsa256_curve_secp256r1,peer_compressed_public,private_key,value);
        break;
    case HTLS_NAMED_CURVE_SECP384R1:
        result=hecdsa384_ecdh256_keygen(&hecdsa384_curve_secp384r1,peer_compressed_public,private_key,value);
        break;
    case HTLS_NAMED_CURVE_SECP521R1:
        result=hecdsa521_ecdh256_keygen(&hecdsa521_curve_secp521r1,peer_compressed_public,private_key,value);
        break;
    case HTLS_NAMED_CURVE_SECP256K1:
        result=hecdsa256_ecdh256_keygen(&hecdsa256_curve_secp256k1,peer_compressed_public,private_key,value);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        result=hecdsa256_ecdh256_keygen(&hecdsa256_curve_brainpoolP256r1,peer_compressed_public,private_key,value);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        result=hecdsa384_ecdh256_keygen(&hecdsa384_curve_brainpoolP384r1,peer_compressed_public,private_key,value);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        result=hecdsa512_ecdh256_keygen(&hecdsa512_curve_brainpoolP512r1,peer_compressed_public,private_key,value);
        break;
    default:
        break;
    }
    if(!result)
    {
        return false;
    }
    memcpy(shared,value,field_bytes);
    *shared_length=field_bytes;
    htls_secure_zero(value,sizeof(value));
    return true;
}

static bool htls_ecdsa_prepare_hash(uint16_t named_curve,const uint8_t *hash,size_t hash_length,uint8_t *hash_buffer)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if((field_bytes==0) || (hash==NULL) || (hash_length==0))
    {
        return false;
    }
    memset(hash_buffer,0,field_bytes);
    if(hash_length>=field_bytes)
    {
        memcpy(hash_buffer,hash,field_bytes);
    }
    else
    {
        memcpy(hash_buffer+field_bytes-hash_length,hash,hash_length);
    }
    return true;
}

static bool htls_ecdsa_sign_hash(uint16_t named_curve,const uint8_t *private_key,size_t private_key_length,const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if((field_bytes==0) || (private_key_length==0) || (private_key_length>field_bytes))
    {
        return false;
    }
    uint8_t key[66]= {0};
    uint8_t hash_buffer[66];
    memcpy(key+field_bytes-private_key_length,private_key,private_key_length);
    if(!htls_ecdsa_prepare_hash(named_curve,hash,hash_length,hash_buffer))
    {
        return false;
    }
    uint8_t raw_signature[132];
    int result=0;
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        result=hecdsa224_sign(&hecdsa224_curve_secp224r1,key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP256R1:
        result=hecdsa256_sign(&hecdsa256_curve_secp256r1,key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP384R1:
        result=hecdsa384_sign(&hecdsa384_curve_secp384r1,key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP521R1:
        result=hecdsa521_sign(&hecdsa521_curve_secp521r1,key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP256K1:
        result=hecdsa256_sign(&hecdsa256_curve_secp256k1,key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        result=hecdsa256_sign(&hecdsa256_curve_brainpoolP256r1,key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        result=hecdsa384_sign(&hecdsa384_curve_brainpoolP384r1,key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        result=hecdsa512_sign(&hecdsa512_curve_brainpoolP512r1,key,hash_buffer,raw_signature);
        break;
    default:
        break;
    }
    htls_secure_zero(key,sizeof(key));
    htls_secure_zero(hash_buffer,sizeof(hash_buffer));
    if(!result)
    {
        return false;
    }
    return hdsa_signature_to_der(raw_signature,2*field_bytes,signature,signature_length);
}

static bool htls_ecdsa_verify_hash(uint16_t named_curve,const uint8_t *public_key,size_t public_key_length,const uint8_t *hash,size_t hash_length,const uint8_t *signature,size_t signature_length)
{
    size_t field_bytes=htls_ec_field_bytes(named_curve);
    if((field_bytes==0) || (public_key_length!=(field_bytes+1)))
    {
        return false;
    }
    uint8_t raw_signature[132];
    size_t raw_signature_length=2*field_bytes;
    if(!hdsa_signature_from_der(signature,signature_length,raw_signature,&raw_signature_length))
    {
        return false;
    }
    uint8_t hash_buffer[66];
    if(!htls_ecdsa_prepare_hash(named_curve,hash,hash_length,hash_buffer))
    {
        return false;
    }
    int result=0;
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        result=hecdsa224_verify(&hecdsa224_curve_secp224r1,public_key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP256R1:
        result=hecdsa256_verify(&hecdsa256_curve_secp256r1,public_key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP384R1:
        result=hecdsa384_verify(&hecdsa384_curve_secp384r1,public_key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP521R1:
        result=hecdsa521_verify(&hecdsa521_curve_secp521r1,public_key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_SECP256K1:
        result=hecdsa256_verify(&hecdsa256_curve_secp256k1,public_key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        result=hecdsa256_verify(&hecdsa256_curve_brainpoolP256r1,public_key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        result=hecdsa384_verify(&hecdsa384_curve_brainpoolP384r1,public_key,hash_buffer,raw_signature);
        break;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        result=hecdsa512_verify(&hecdsa512_curve_brainpoolP512r1,public_key,hash_buffer,raw_signature);
        break;
    default:
        break;
    }
    return result!=0;
}

static bool htls_oid_equals(const uint8_t *value,size_t value_length,const uint8_t *oid,size_t oid_length)
{
    return (value_length==oid_length) && (memcmp(value,oid,oid_length)==0);
}

static bool htls_der_read_oid(const uint8_t *data,size_t length,size_t *offset,const uint8_t **oid,size_t *oid_length)
{
    if((*offset+2)>length || (data[*offset]!=0x06))
    {
        return false;
    }
    size_t length_value=data[*offset+1];
    if((*offset+2+length_value)>length)
    {
        return false;
    }
    *oid=data+*offset+2;
    *oid_length=length_value;
    *offset+=2+length_value;
    return true;
}

static uint16_t htls_ec_curve_from_algorithm(const hasn1_file_pem_slice_t *algorithm)
{
    if((algorithm==NULL) || (algorithm->data==NULL) || (algorithm->length<2) || (algorithm->data[0]!=0x30))
    {
        return 0;
    }
    const uint8_t *data=algorithm->data;
    size_t length=algorithm->length;
    size_t offset=1;
    if((data[offset]&0x80)!=0)
    {
        size_t count=data[offset]&0x7F;
        if((count==0) || (count>4) || ((offset+1+count)>length))
        {
            return 0;
        }
        offset+=1+count;
    }
    else
    {
        offset++;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    if(!htls_der_read_oid(data,length,&offset,&oid,&oid_length))
    {
        return 0;
    }
    if(!htls_der_read_oid(data,length,&offset,&oid,&oid_length))
    {
        return 0;
    }
    static const uint8_t oid_p224[]= {0x2B,0x81,0x04,0x00,0x21};
    static const uint8_t oid_p256[]= {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    static const uint8_t oid_p384[]= {0x2B,0x81,0x04,0x00,0x22};
    static const uint8_t oid_p521[]= {0x2B,0x81,0x04,0x00,0x23};
    static const uint8_t oid_k256[]= {0x2B,0x81,0x04,0x00,0x0A};
    static const uint8_t oid_bp256[]= {0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x07};
    static const uint8_t oid_bp384[]= {0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0B};
    static const uint8_t oid_bp512[]= {0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0D};
    if(htls_oid_equals(oid,oid_length,oid_p224,sizeof(oid_p224))) return HTLS_NAMED_CURVE_SECP224R1;
    if(htls_oid_equals(oid,oid_length,oid_p256,sizeof(oid_p256))) return HTLS_NAMED_CURVE_SECP256R1;
    if(htls_oid_equals(oid,oid_length,oid_p384,sizeof(oid_p384))) return HTLS_NAMED_CURVE_SECP384R1;
    if(htls_oid_equals(oid,oid_length,oid_p521,sizeof(oid_p521))) return HTLS_NAMED_CURVE_SECP521R1;
    if(htls_oid_equals(oid,oid_length,oid_k256,sizeof(oid_k256))) return HTLS_NAMED_CURVE_SECP256K1;
    if(htls_oid_equals(oid,oid_length,oid_bp256,sizeof(oid_bp256))) return HTLS_NAMED_CURVE_BRAINPOOLP256R1;
    if(htls_oid_equals(oid,oid_length,oid_bp384,sizeof(oid_bp384))) return HTLS_NAMED_CURVE_BRAINPOOLP384R1;
    if(htls_oid_equals(oid,oid_length,oid_bp512,sizeof(oid_bp512))) return HTLS_NAMED_CURVE_BRAINPOOLP512R1;
    return 0;
}

static bool htls_bit_string_value(const hasn1_file_pem_slice_t *slice,const uint8_t **value,size_t *value_length)
{
    if((slice==NULL) || (slice->data==NULL) || (slice->length<3) || (slice->data[0]!=0x03))
    {
        return false;
    }
    size_t offset=1;
    size_t content_length=0;
    if((slice->data[offset]&0x80)!=0)
    {
        size_t count=slice->data[offset]&0x7F;
        if((count==0) || (count>4) || ((offset+1+count)>slice->length))
        {
            return false;
        }
        for(size_t i=0; i<count; i++)
        {
            content_length=(content_length<<8)|slice->data[offset+1+i];
        }
        offset+=1+count;
    }
    else
    {
        content_length=slice->data[offset];
        offset++;
    }
    if((content_length==0) || ((offset+content_length)>slice->length) || (slice->data[offset]!=0))
    {
        return false;
    }
    *value=slice->data+offset+1;
    *value_length=content_length-1;
    return true;
}

static bool htls_pss_info_from_algorithm(const hasn1_file_pem_slice_t *algorithm,htls_rsa_pss_info_t *info)
{
    if((algorithm==NULL) || (algorithm->data==NULL) || (algorithm->length==0) || (info==NULL))
    {
        return false;
    }
    memset(info,0,sizeof(*info));
    hx509_pss_parameters_t params;
    if(!hx509_pss_parameters_parse(algorithm->data,algorithm->length,&params))
    {
        return false;
    }
    info->flags.has_parameters=params.has_parameters;
    switch(params.hash)
    {
    case HX509_DIGEST_ALGORITHM_SHA1:
        info->htls_tls_hash=HPSS_HASH_SHA1;
        break;
    case HX509_DIGEST_ALGORITHM_SHA224:
        info->htls_tls_hash=HPSS_HASH_SHA224;
        break;
    case HX509_DIGEST_ALGORITHM_SHA256:
        info->htls_tls_hash=HPSS_HASH_SHA256;
        break;
    case HX509_DIGEST_ALGORITHM_SHA384:
        info->htls_tls_hash=HPSS_HASH_SHA384;
        break;
    case HX509_DIGEST_ALGORITHM_SHA512:
        info->htls_tls_hash=HPSS_HASH_SHA512;
        break;
    default:
        return false;
    }
    switch(params.mgf_hash)
    {
    case HX509_DIGEST_ALGORITHM_SHA1:
        info->mgf_hash=HPSS_HASH_SHA1;
        break;
    case HX509_DIGEST_ALGORITHM_SHA224:
        info->mgf_hash=HPSS_HASH_SHA224;
        break;
    case HX509_DIGEST_ALGORITHM_SHA256:
        info->mgf_hash=HPSS_HASH_SHA256;
        break;
    case HX509_DIGEST_ALGORITHM_SHA384:
        info->mgf_hash=HPSS_HASH_SHA384;
        break;
    case HX509_DIGEST_ALGORITHM_SHA512:
        info->mgf_hash=HPSS_HASH_SHA512;
        break;
    default:
        return false;
    }
    if(params.salt_length>0xFFFFu)
    {
        return false;
    }
    info->salt_length=(uint16_t)params.salt_length;
    return true;
}

static uint16_t htls_pss_pss_scheme(uint8_t hash)
{
    switch(hash)
    {
    case HPSS_HASH_SHA256:
        return HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
    case HPSS_HASH_SHA384:
        return HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
    case HPSS_HASH_SHA512:
        return HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
    default:
        return 0;
    }
}

static uint8_t htls_pss_hash_from_scheme(uint16_t scheme)
{
    switch(scheme)
    {
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256:
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256:
        return HPSS_HASH_SHA256;
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384:
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384:
        return HPSS_HASH_SHA384;
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512:
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512:
        return HPSS_HASH_SHA512;
    default:
        return 0;
    }
}

static bool htls_pss_scheme_is_pss(uint16_t scheme)
{
    return (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256)
           || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)
           || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)
           || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256)
           || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
           || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512);
}

static bool htls_pss_scheme_is_pss_pss(uint16_t scheme)
{
    return (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256)
           || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
           || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512);
}

typedef struct
{
    hx509_signature_algorithm_t hx509_algorithm;
    hasn1_file_pem_pkey_algorithm_t pkey_algorithm;
    uint16_t tls_scheme;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t signature_bytes;
}   htls_pq_info_t;

static const htls_pq_info_t htls_pq_info_table[]=
{
    {HX509_SIGNATURE_ALGORITHM_ML_DSA_44,HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44,HTLS_SIGNATURE_ALGORITHM_ML_DSA_44,HMLDSA44_PUBLIC_KEY_BYTES,HMLDSA44_SECRET_KEY_BYTES,HMLDSA44_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_ML_DSA_65,HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_65,HTLS_SIGNATURE_ALGORITHM_ML_DSA_65,HMLDSA65_PUBLIC_KEY_BYTES,HMLDSA65_SECRET_KEY_BYTES,HMLDSA65_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_ML_DSA_87,HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_87,HTLS_SIGNATURE_ALGORITHM_ML_DSA_87,HMLDSA87_PUBLIC_KEY_BYTES,HMLDSA87_SECRET_KEY_BYTES,HMLDSA87_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_128S,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128S_SECRET_KEY_BYTES,HSLHDSA_SHA2_128S_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_128F,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F,HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128F_SECRET_KEY_BYTES,HSLHDSA_SHA2_128F_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_192S,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S,HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_192S_SECRET_KEY_BYTES,HSLHDSA_SHA2_192S_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_192F,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F,HSLHDSA_SHA2_192F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_192F_SECRET_KEY_BYTES,HSLHDSA_SHA2_192F_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_256S,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S,HSLHDSA_SHA2_256S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_256S_SECRET_KEY_BYTES,HSLHDSA_SHA2_256S_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_256F,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F,HSLHDSA_SHA2_256F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_256F_SECRET_KEY_BYTES,HSLHDSA_SHA2_256F_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_128S,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S,HSLHDSA_SHAKE_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128S_SECRET_KEY_BYTES,HSLHDSA_SHAKE_128S_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_128F,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F,HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES,HSLHDSA_SHAKE_128F_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_192S,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S,HSLHDSA_SHAKE_192S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_192S_SECRET_KEY_BYTES,HSLHDSA_SHAKE_192S_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_192F,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F,HSLHDSA_SHAKE_192F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_192F_SECRET_KEY_BYTES,HSLHDSA_SHAKE_192F_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_256S,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S,HSLHDSA_SHAKE_256S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_256S_SECRET_KEY_BYTES,HSLHDSA_SHAKE_256S_SIGNATURE_BYTES},
    {HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F,HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_256F,HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F,HSLHDSA_SHAKE_256F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_256F_SECRET_KEY_BYTES,HSLHDSA_SHAKE_256F_SIGNATURE_BYTES},
};

static const htls_pq_info_t *htls_pq_info_get(htls_pq_signature_algorithm_t algorithm)
{
    if((algorithm<HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44)
            || (algorithm>HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F))
    {
        return NULL;
    }
    return &htls_pq_info_table[(size_t)algorithm-HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44];
}

static hx509_signature_algorithm_t htls_pq_hx509_algorithm(htls_pq_signature_algorithm_t algorithm)
{
    const htls_pq_info_t *info=htls_pq_info_get(algorithm);
    return (info!=NULL)?info->hx509_algorithm:HX509_SIGNATURE_ALGORITHM_UNKNOWN;
}

static uint16_t htls_pq_tls_scheme(htls_pq_signature_algorithm_t algorithm)
{
    const htls_pq_info_t *info=htls_pq_info_get(algorithm);
    return (info!=NULL)?info->tls_scheme:0;
}

static htls_pq_signature_algorithm_t htls_pq_from_tls_scheme(uint16_t scheme)
{
    for(size_t i=0; i<(sizeof(htls_pq_info_table)/sizeof(htls_pq_info_table[0])); i++)
    {
        if(htls_pq_info_table[i].tls_scheme==scheme)
        {
            return (htls_pq_signature_algorithm_t)(HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44+i);
        }
    }
    return HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
}

static htls_pq_signature_algorithm_t htls_pq_from_asn1_pkey(hasn1_file_pem_pkey_algorithm_t algorithm)
{
    if((algorithm>=HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44)
            && (algorithm<=HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_256F))
    {
        return (htls_pq_signature_algorithm_t)(HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44
                +(algorithm-HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44));
    }
    return HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
}

static bool htls_pq_signature_size(htls_pq_signature_algorithm_t algorithm,size_t *size)
{
    const htls_pq_info_t *info=htls_pq_info_get(algorithm);
    if((info==NULL) || (size==NULL))
    {
        return false;
    }
    *size=info->signature_bytes;
    return true;
}

static bool htls_pq_secret_key_size(htls_pq_signature_algorithm_t algorithm,size_t *size)
{
    const htls_pq_info_t *info=htls_pq_info_get(algorithm);
    if((info==NULL) || (size==NULL))
    {
        return false;
    }
    *size=info->secret_key_bytes;
    return true;
}

static bool htls_pq_public_key_size(htls_pq_signature_algorithm_t algorithm,size_t *size)
{
    const htls_pq_info_t *info=htls_pq_info_get(algorithm);
    if((info==NULL) || (size==NULL))
    {
        return false;
    }
    *size=info->public_key_bytes;
    return true;
}

static size_t htls_pq_seed_size(htls_pq_signature_algorithm_t algorithm)
{
    switch(algorithm)
    {
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44:
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_65:
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_87:
        return HMLDSA_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        return HSLHDSA_SHA2_128S_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        return HSLHDSA_SHA2_128F_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
        return HSLHDSA_SHA2_192S_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
        return HSLHDSA_SHA2_192F_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
        return HSLHDSA_SHA2_256S_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
        return HSLHDSA_SHA2_256F_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
        return HSLHDSA_SHAKE_128S_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        return HSLHDSA_SHAKE_128F_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
        return HSLHDSA_SHAKE_192S_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
        return HSLHDSA_SHAKE_192F_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
        return HSLHDSA_SHAKE_256S_SEED_BYTES;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        return HSLHDSA_SHAKE_256F_SEED_BYTES;
    default:
        return 0;
    }
}

static bool htls_pq_keypair_derand(htls_pq_signature_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed)
{
    if((public_key==NULL) || (secret_key==NULL) || (seed==NULL))
    {
        return false;
    }
    switch(algorithm)
    {
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44:
        return hmldsa44_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_65:
        return hmldsa65_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_87:
        return hmldsa87_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        return hslhdsa_sha2_128s_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        return hslhdsa_sha2_128f_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
        return hslhdsa_sha2_192s_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
        return hslhdsa_sha2_192f_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
        return hslhdsa_sha2_256s_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
        return hslhdsa_sha2_256f_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
        return hslhdsa_shake_128s_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        return hslhdsa_shake_128f_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
        return hslhdsa_shake_192s_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
        return hslhdsa_shake_192f_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
        return hslhdsa_shake_256s_keypair_derand(public_key,secret_key,seed);
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        return hslhdsa_shake_256f_keypair_derand(public_key,secret_key,seed);
    default:
        return false;
    }
}

static bool htls_pq_algorithm_identifier_der(htls_pq_signature_algorithm_t algorithm,uint8_t *output,size_t capacity,size_t *output_length)
{
    if((htls_pq_info_get(algorithm)==NULL) || (output==NULL) || (output_length==NULL) || (capacity<13))
    {
        return false;
    }
    static const uint8_t prefix[12]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03};
    memcpy(output,prefix,sizeof(prefix));
    output[12]=(uint8_t)(0x10+(size_t)algorithm);
    *output_length=13;
    return true;
}

static bool htls_pq_sign(htls_pq_signature_algorithm_t algorithm,const uint8_t *message,size_t message_length,
                         const uint8_t *secret_key,size_t secret_key_length,uint8_t *signature,size_t *signature_length)
{
    const htls_pq_info_t *info=htls_pq_info_get(algorithm);
    if((info==NULL) || (secret_key==NULL) || (secret_key_length!=info->secret_key_bytes)
            || (signature==NULL) || (signature_length==NULL) || (*signature_length<info->signature_bytes))
    {
        return false;
    }
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    if((algorithm>=HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44)
            && (algorithm<=HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_87))
    {
        key.ml_dsa_secret=secret_key;
        key.ml_dsa_secret_length=secret_key_length;
    }
    else
    {
        key.slh_dsa_secret=secret_key;
        key.slh_dsa_secret_length=secret_key_length;
    }
    bool ok=hx509_tbs_sign(info->hx509_algorithm,message,message_length,&key,signature,signature_length);
    htls_secure_zero(&key,sizeof(key));
    return ok;
}

static bool htls_pq_verify(htls_pq_signature_algorithm_t algorithm,const uint8_t *spki,size_t spki_length,
                           const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length)
{
    uint8_t algorithm_identifier[13];
    size_t algorithm_identifier_length=0;
    if((spki==NULL) || (spki_length==0) || (signature==NULL)
            || !htls_pq_algorithm_identifier_der(algorithm,algorithm_identifier,sizeof(algorithm_identifier),&algorithm_identifier_length))
    {
        return false;
    }
    return hx509_public_key_verify(spki,spki_length,algorithm_identifier,algorithm_identifier_length,
                                   signature,signature_length,message,message_length);
}
