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
    case HTLS_MAC_SHA1:
        return htls_hmac_sha1(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    case HTLS_MAC_SHA256:
        return htls_hmac_sha256(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    case HTLS_MAC_SHA384:
        return htls_hmac_sha384(key,key_length,header,sizeof(header),fragment,fragment_length,output);
    default:
        break;
    }
    return false;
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
    if(context->transcript_buffer!=NULL)
    {
        if((length <= (context->transcript_capacity-context->transcript_length)))
        {
            memcpy(context->transcript_buffer+context->transcript_length,data,length);
            context->transcript_length+=length;
        }
        else
        {
            context->transcript_overflow=true;
        }
    }
    return true;
}

static bool htls_transcript_hash(const htls_context_t *context,uint8_t *output,size_t *output_length)
{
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

static const htls_cipher_suite_info_t *htls_cipher_suite_info_get(uint16_t suite)
{
    for(size_t i=0; i<(sizeof(htls_cipher_suite_infos)/sizeof(htls_cipher_suite_infos[0])); i++)
    {
        if(htls_cipher_suite_infos[i].identifier==suite)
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

static bool htls_cipher_suite_allowed(const htls_context_t *context,uint16_t suite)
{
    if((context->config.cipher_suites==NULL) || (context->config.cipher_suite_count==0))
    {
        return true;
    }
    for(size_t i=0; i<context->config.cipher_suite_count; i++)
    {
        if(context->config.cipher_suites[i]==suite)
        {
            return true;
        }
    }
    return false;
}

static bool htls_negotiate_encrypt_then_mac(htls_context_t *context,uint16_t suite,bool peer_supports)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if(info==NULL)
    {
        context->encrypt_then_mac=false;
        return false;
    }
    if(info->protection!=HTLS_PROTECTION_CBC)
    {
        context->encrypt_then_mac=false;
        return true;
    }
#if !HTLS_ENABLE_INSECURE_MTE
    if(peer_supports)
    {
        context->encrypt_then_mac=true;
        return true;
    }
    context->encrypt_then_mac=false;
    return false;
#else
    if(context->config.encrypt_then_mac==HTLS_ETM_DISABLED)
    {
        context->encrypt_then_mac=false;
        return true;
    }
    if(peer_supports)
    {
        context->encrypt_then_mac=true;
        return true;
    }
    context->encrypt_then_mac=false;
    if(context->config.encrypt_then_mac==HTLS_ETM_REQUIRE)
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
    if(info==NULL)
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
    return true;
}

static bool htls_rsa_public_operation(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *input,uint8_t *output,size_t *output_length)
{
    size_t offset=0;
    while((offset<n_length) && (n[offset]==0))
    {
        offset++;
    }
    size_t modulus_length=n_length-offset;
    size_t key_bytes=0;
    if(modulus_length <= 128) key_bytes=128;
    else if(modulus_length <= 256) key_bytes=256;
    else if(modulus_length <= 384) key_bytes=384;
    else if(modulus_length <= 512) key_bytes=512;
    else return false;

    if(*output_length < key_bytes)
    {
        return false;
    }

    uint8_t cipher[512]= {0};
    uint8_t data_block[512]= {0};
    memcpy(data_block,input,key_bytes);

    bool ok=false;
#define HTLS_RSA_PUBLIC(size) \
    do { \
        hrsa##size##_public_key_t key; \
        memset(&key,0,sizeof(key)); \
        hrsa##size##_public_key_load_n(&key,n,n_length); \
        hrsa##size##_public_key_load_e(&key,e,e_length); \
        hrsa##size##_context_t rsa_ctx; \
        ok=hrsa##size##_decipher(&rsa_ctx,cipher,data_block,&key); \
    } while(0)
    if(key_bytes==128) HTLS_RSA_PUBLIC(1024);
    else if(key_bytes==256) HTLS_RSA_PUBLIC(2048);
    else if(key_bytes==384) HTLS_RSA_PUBLIC(3072);
    else HTLS_RSA_PUBLIC(4096);
#undef HTLS_RSA_PUBLIC
    if(!ok)
    {
        return false;
    }
    memcpy(output,cipher,key_bytes);
    *output_length=key_bytes;
    return true;
}

static void htls_rsa_crt_set_key(hx509_private_key_t *key,const htls_config_t *config)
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
    size_t offset=0;
    while((offset<n_length) && (n[offset]==0))
    {
        offset++;
    }
    size_t modulus_length=n_length-offset;
    size_t key_bytes=0;
    if(modulus_length <= 128) key_bytes=128;
    else if(modulus_length <= 256) key_bytes=256;
    else if(modulus_length <= 384) key_bytes=384;
    else if(modulus_length <= 512) key_bytes=512;
    else return false;

    if(*output_length < key_bytes)
    {
        return false;
    }
    if((input_length==0) || (input_length>key_bytes))
    {
        return false;
    }

    uint8_t cipher[512]= {0};
    uint8_t data_block[512]= {0};
    memcpy(data_block+key_bytes-input_length,input,input_length);

    bool use_crt=(p!=NULL) && (p_length>0) && (q!=NULL) && (q_length>0)
                 && (dp!=NULL) && (dp_length>0) && (dq!=NULL) && (dq_length>0)
                 && (qinv!=NULL) && (qinv_length>0);
    bool ok=false;
    if(use_crt)
    {
#define HTLS_RSA_PRIVATE_CRT(size) \
        do { \
            hrsa##size##_private_key_crt_t key; \
            memset(&key,0,sizeof(key)); \
            huint##size##_load_be(&key.p,p,p_length); \
            huint##size##_load_be(&key.q,q,q_length); \
            huint##size##_load_be(&key.dp,dp,dp_length); \
            huint##size##_load_be(&key.dq,dq,dq_length); \
            huint##size##_load_be(&key.qinv,qinv,qinv_length); \
            hrsa_crt_context_t *crt_ctx=(hrsa_crt_context_t *)hmalloc(sizeof(hrsa_crt_context_t)); \
            if(crt_ctx!=NULL) \
            { \
                memset(crt_ctx,0,sizeof(*crt_ctx)); \
                ok=hrsa##size##_encipher_crt(crt_ctx,cipher,data_block,&key); \
                htls_secure_zero(crt_ctx,sizeof(*crt_ctx)); \
                hfree(crt_ctx); \
            } \
        } while(0)
        if(key_bytes==128) HTLS_RSA_PRIVATE_CRT(1024);
        else if(key_bytes==256) HTLS_RSA_PRIVATE_CRT(2048);
        else if(key_bytes==384) HTLS_RSA_PRIVATE_CRT(3072);
        else HTLS_RSA_PRIVATE_CRT(4096);
#undef HTLS_RSA_PRIVATE_CRT
    }
    else
    {
#define HTLS_RSA_PRIVATE(size) \
        do { \
            hrsa##size##_private_key_t key; \
            memset(&key,0,sizeof(key)); \
            hrsa##size##_private_key_load_n(&key,n,n_length); \
            hrsa##size##_private_key_load_d(&key,d,d_length); \
            hrsa##size##_context_t rsa_ctx; \
            ok=hrsa##size##_encipher(&rsa_ctx,cipher,data_block,&key); \
        } while(0)
        if(key_bytes==128) HTLS_RSA_PRIVATE(1024);
        else if(key_bytes==256) HTLS_RSA_PRIVATE(2048);
        else if(key_bytes==384) HTLS_RSA_PRIVATE(3072);
        else HTLS_RSA_PRIVATE(4096);
#undef HTLS_RSA_PRIVATE
    }
    if(!ok)
    {
        return false;
    }
    memcpy(output,cipher,key_bytes);
    *output_length=key_bytes;
    return true;
}

static bool htls_rsa_private_operation(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,const uint8_t *input,size_t input_length,uint8_t *output,size_t *output_length)
{
    return htls_rsa_private_operation_ex(n,n_length,d,d_length,NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,input,input_length,output,output_length);
}

static bool htls_rsa_key_size(const uint8_t *n,size_t n_length,size_t *key_bytes)
{
    size_t offset=0;
    while((offset<n_length) && (n[offset]==0))
    {
        offset++;
    }
    size_t modulus_length=n_length-offset;
    if(modulus_length <= 128) *key_bytes=128;
    else if(modulus_length <= 256) *key_bytes=256;
    else if(modulus_length <= 384) *key_bytes=384;
    else if(modulus_length <= 512) *key_bytes=512;
    else return false;
    return true;
}

static bool htls_rsa_digest_info(uint8_t hash_algorithm,const uint8_t *hash,size_t hash_length,uint8_t *digest_info,size_t *digest_info_length)
{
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
    if(!htls_rsa_digest_info(hash_algorithm,hash,hash_length,digest_info,&digest_info_length))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_key_size(n,n_length,&key_bytes))
    {
        return false;
    }
    if((signature_length==0) || (signature_length>key_bytes))
    {
        return false;
    }
    uint8_t input[512]= {0};
    memcpy(input+key_bytes-signature_length,signature,signature_length);
    uint8_t data_block[512]= {0};
    size_t output_length=sizeof(data_block);
    if(!htls_rsa_public_operation(n,n_length,e,e_length,input,data_block,&output_length))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hpkcs1_check_padding(data_block,key_bytes,&value,&value_length))
    {
        return false;
    }
    return (value_length==digest_info_length) && (memcmp(value,digest_info,digest_info_length)==0);
}

static bool htls_rsa_verify_message(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    uint8_t hash[64];
    size_t hash_length=0;
    switch(hash_algorithm)
    {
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

static bool htls_rsa_verify_sha256(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    return htls_rsa_verify_message(4,n,n_length,e,e_length,message,message_length,signature,signature_length);
}

static bool htls_rsa_sign_hash_ex(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length)
{
    uint8_t digest_info[128];
    size_t digest_info_length=0;
    if(!htls_rsa_digest_info(hash_algorithm,hash,hash_length,digest_info,&digest_info_length))
    {
        return false;
    }
    size_t key_bytes=0;
    if(!htls_rsa_key_size(n,n_length,&key_bytes))
    {
        return false;
    }
    if(*signature_length < key_bytes)
    {
        return false;
    }
    uint8_t data_block[512]= {0};
    if(!hpkcs1_padding(data_block,key_bytes,digest_info,digest_info_length,HPKCS1_BT_TYPE_1))
    {
        return false;
    }
    uint8_t cipher[512]= {0};
    size_t output_length=sizeof(cipher);
    if(!htls_rsa_private_operation_ex(n,n_length,d,d_length,p,p_length,q,q_length,dp,dp_length,dq,dq_length,qinv,qinv_length,data_block,key_bytes,cipher,&output_length))
    {
        return false;
    }
    memcpy(signature,cipher,key_bytes);
    *signature_length=key_bytes;
    return true;
}

static bool htls_rsa_sign_hash(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length)
{
    return htls_rsa_sign_hash_ex(hash_algorithm,n,n_length,d,d_length,NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,hash,hash_length,signature,signature_length);
}

static bool htls_rsa_sign_hash_config(const htls_config_t *config,uint8_t hash_algorithm,const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length)
{
    if(config==NULL)
    {
        return false;
    }
    return htls_rsa_sign_hash_ex(hash_algorithm,config->rsa_n,config->rsa_n_length,config->rsa_d,config->rsa_d_length,
                                 config->rsa_p,config->rsa_p_length,config->rsa_q,config->rsa_q_length,
                                 config->rsa_dp,config->rsa_dp_length,config->rsa_dq,config->rsa_dq_length,
                                 config->rsa_qinv,config->rsa_qinv_length,hash,hash_length,signature,signature_length);
}

static bool htls_rsa_sign_hash_sha256(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,const uint8_t hash[32],uint8_t *signature,size_t *signature_length)
{
    return htls_rsa_sign_hash(4,n,n_length,d,d_length,hash,32,signature,signature_length);
}

static bool htls_rsa_encrypt_premaster(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *premaster,uint8_t *cipher,size_t *cipher_length)
{
    size_t key_bytes=0;
    if(!htls_rsa_key_size(n,n_length,&key_bytes))
    {
        return false;
    }
    uint8_t data_block[512]= {0};
    if(!hpkcs1_padding(data_block,key_bytes,premaster,48,HPKCS1_BT_TYPE_2))
    {
        return false;
    }
    size_t output_length=sizeof(data_block);
    if(!htls_rsa_public_operation(n,n_length,e,e_length,data_block,cipher,&output_length))
    {
        return false;
    }
    *cipher_length=output_length;
    return true;
}

static bool htls_rsa_pkcs1_unpad(const uint8_t *block,size_t block_length,const uint8_t **data,size_t *data_length)
{
    uint8_t difference=0;
    difference|=block[0];
    difference|=(uint8_t)(block[1]^0x02);
    size_t separator=0;
    uint8_t found=0;
    for(size_t i=2; i<block_length; i++)
    {
        uint8_t is_zero=(block[i]==0)?0xFF:0x00;
        uint8_t take_bit=(uint8_t)(is_zero&(uint8_t)(~found));
        size_t take=(size_t)0-(size_t)(take_bit&0x01);
        separator=(separator&(~take))|(i&take);
        found|=is_zero;
    }
    difference|=(uint8_t)(~found);
    difference|=(separator>=10)?0x00:0xFF;
    if(difference!=0)
    {
        return false;
    }
    *data=block+separator+1;
    *data_length=block_length-separator-1;
    return true;
}

static bool htls_rsa_decrypt_premaster_ex(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *cipher,size_t cipher_length,uint8_t *premaster)
{
    size_t key_bytes=0;
    if(!htls_rsa_key_size(n,n_length,&key_bytes))
    {
        return false;
    }
    uint8_t data_block[512]= {0};
    size_t output_length=sizeof(data_block);
    if(!htls_rsa_private_operation_ex(n,n_length,d,d_length,p,p_length,q,q_length,dp,dp_length,dq,dq_length,qinv,qinv_length,cipher,cipher_length,data_block,&output_length))
    {
        return false;
    }
    const uint8_t *data=NULL;
    size_t data_length=0;
    if(!hpkcs1_check_padding(data_block,key_bytes,&data,&data_length))
    {
        return false;
    }
    if(data_length != 48)
    {
        htls_secure_zero(data_block,sizeof(data_block));
        return false;
    }
    memcpy(premaster,data,48);
    htls_secure_zero(data_block,sizeof(data_block));
    return true;
}

static bool htls_rsa_decrypt_premaster(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,const uint8_t *cipher,size_t cipher_length,uint8_t *premaster)
{
    return htls_rsa_decrypt_premaster_ex(n,n_length,d,d_length,NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,cipher,cipher_length,premaster);
}

static bool htls_rsa_decrypt_premaster_config(const htls_config_t *config,const uint8_t *cipher,size_t cipher_length,uint8_t *premaster)
{
    if(config==NULL)
    {
        return false;
    }
    return htls_rsa_decrypt_premaster_ex(config->rsa_n,config->rsa_n_length,config->rsa_d,config->rsa_d_length,
                                         config->rsa_p,config->rsa_p_length,config->rsa_q,config->rsa_q_length,
                                         config->rsa_dp,config->rsa_dp_length,config->rsa_dq,config->rsa_dq_length,
                                         config->rsa_qinv,config->rsa_qinv_length,cipher,cipher_length,premaster);
}

static bool htls_derive_master_secret(htls_context_t *context)
{
    size_t premaster_length=context->premaster_length;
    if(premaster_length==0)
    {
        premaster_length=48;
    }
    if(context->use_extended_master_secret)
    {
        uint8_t session_hash[48];
        size_t session_hash_length=0;
        if(!htls_transcript_hash(context,session_hash,&session_hash_length))
        {
            return false;
        }
        return htls_prf(context->prf_hash,context->premaster_secret,premaster_length,"extended master secret",session_hash,session_hash_length,NULL,0,context->master_secret,sizeof(context->master_secret));
    }
    return htls_prf(context->prf_hash,context->premaster_secret,premaster_length,"master secret",context->client_random,sizeof(context->client_random),context->server_random,sizeof(context->server_random),context->master_secret,sizeof(context->master_secret));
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
    memset(&context->protection,0,sizeof(context->protection));
    memset(context->read_enc_key,0,sizeof(context->read_enc_key));
    memset(context->write_enc_key,0,sizeof(context->write_enc_key));
    memset(context->read_iv,0,sizeof(context->read_iv));
    memset(context->write_iv,0,sizeof(context->write_iv));

    size_t offset=0;
    memcpy(context->protection.cbc.read_mac,key_block+offset,context->mac_key_length);
    offset+=context->mac_key_length;
    memcpy(context->protection.cbc.write_mac,key_block+offset,context->mac_key_length);
    offset+=context->mac_key_length;
    memcpy(context->read_enc_key,key_block+offset,context->enc_key_length);
    offset+=context->enc_key_length;
    memcpy(context->write_enc_key,key_block+offset,context->enc_key_length);
    offset+=context->enc_key_length;
    memcpy(context->read_iv,key_block+offset,context->fixed_iv_length);
    offset+=context->fixed_iv_length;
    memcpy(context->write_iv,key_block+offset,context->fixed_iv_length);

    if(context->role==HTLS_ROLE_CLIENT)
    {
        uint8_t temp[HTLS_MAX_HASH_LENGTH];
        memcpy(temp,context->protection.cbc.read_mac,context->mac_key_length);
        memcpy(context->protection.cbc.read_mac,context->protection.cbc.write_mac,context->mac_key_length);
        memcpy(context->protection.cbc.write_mac,temp,context->mac_key_length);
        memcpy(temp,context->read_enc_key,context->enc_key_length);
        memcpy(context->read_enc_key,context->write_enc_key,context->enc_key_length);
        memcpy(context->write_enc_key,temp,context->enc_key_length);
        uint8_t iv_temp[12];
        memcpy(iv_temp,context->read_iv,context->fixed_iv_length);
        memcpy(context->read_iv,context->write_iv,context->fixed_iv_length);
        memcpy(context->write_iv,iv_temp,context->fixed_iv_length);
    }

    if(context->suite_info!=NULL)
    {
        if(context->suite_info->protection==HTLS_PROTECTION_CBC)
        {
            if(haes_set_decrypt_key(context->read_enc_key,(int)(context->enc_key_length*8),&context->protection.cbc.read_aes)!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
            if(haes_set_encrypt_key(context->write_enc_key,(int)(context->enc_key_length*8),&context->protection.cbc.write_aes)!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
        }
        else if(context->suite_info->protection==HTLS_PROTECTION_GCM)
        {
            if(haes_gcm_set_key(&context->protection.gcm.read,context->read_enc_key,(int)(context->enc_key_length*8))!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
            if(haes_gcm_set_key(&context->protection.gcm.write,context->write_enc_key,(int)(context->enc_key_length*8))!=0)
            {
                htls_secure_zero(key_block,sizeof(key_block));
                return false;
            }
        }
    }
    htls_secure_zero(key_block,sizeof(key_block));
    return true;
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
        return 32;
    case HTLS_NAMED_CURVE_SECP384R1:
        return 48;
    case HTLS_NAMED_CURVE_SECP521R1:
        return 66;
    case HTLS_NAMED_CURVE_X25519:
        return 32;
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
    if(named_curve==HTLS_NAMED_CURVE_X25519)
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
    if(named_curve==HTLS_NAMED_CURVE_X25519)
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
        result=hecdsa256_public_key_decompress(&hecdsa256_curve_brainpoolP256r1,compressed,uncompressed);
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

static bool htls_ec_keygen(uint16_t named_curve,uint8_t *compressed_public,uint8_t *private_key)
{
    if(named_curve==HTLS_NAMED_CURVE_X25519)
    {
        return hx25519_keygen(compressed_public,private_key);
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
        result=hecdsa256_keygen(&hecdsa256_curve_brainpoolP256r1,compressed_public,private_key);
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
    if(named_curve==HTLS_NAMED_CURVE_X25519)
    {
        hx25519_scalarmult(shared,private_key,peer_compressed_public);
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
        result=hecdsa256_ecdh256_keygen(&hecdsa256_curve_brainpoolP256r1,peer_compressed_public,private_key,value);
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
        result=hecdsa256_sign(&hecdsa256_curve_brainpoolP256r1,key,hash_buffer,raw_signature);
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
        result=hecdsa256_verify(&hecdsa256_curve_brainpoolP256r1,public_key,hash_buffer,raw_signature);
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
    if(htls_oid_equals(oid,oid_length,oid_p224,sizeof(oid_p224))) return HTLS_NAMED_CURVE_SECP224R1;
    if(htls_oid_equals(oid,oid_length,oid_p256,sizeof(oid_p256))) return HTLS_NAMED_CURVE_SECP256R1;
    if(htls_oid_equals(oid,oid_length,oid_p384,sizeof(oid_p384))) return HTLS_NAMED_CURVE_SECP384R1;
    if(htls_oid_equals(oid,oid_length,oid_p521,sizeof(oid_p521))) return HTLS_NAMED_CURVE_SECP521R1;
    if(htls_oid_equals(oid,oid_length,oid_k256,sizeof(oid_k256))) return HTLS_NAMED_CURVE_SECP256K1;
    if(htls_oid_equals(oid,oid_length,oid_bp256,sizeof(oid_bp256))) return HTLS_NAMED_CURVE_BRAINPOOLP256R1;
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
    info->has_parameters=params.has_parameters;
    switch(params.hash)
    {
    case HX509_DIGEST_ALGORITHM_SHA1:
        info->hash=HPSS_HASH_SHA1;
        break;
    case HX509_DIGEST_ALGORITHM_SHA224:
        info->hash=HPSS_HASH_SHA224;
        break;
    case HX509_DIGEST_ALGORITHM_SHA256:
        info->hash=HPSS_HASH_SHA256;
        break;
    case HX509_DIGEST_ALGORITHM_SHA384:
        info->hash=HPSS_HASH_SHA384;
        break;
    case HX509_DIGEST_ALGORITHM_SHA512:
        info->hash=HPSS_HASH_SHA512;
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
    if(params.salt_length>HPSS_MAX_SALT_BYTES)
    {
        return false;
    }
    info->salt_length=(uint8_t)params.salt_length;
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
