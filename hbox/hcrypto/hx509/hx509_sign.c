/***************************************************************
 * Name:      hx509_sign.c
 * Purpose:   实现证书TBS签名
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"
#include "../hrsa.h"
#include "../hsecurezero.h"
#include "../hmldsa.h"
#include "../hslhdsa.h"
#include "../hlms.h"

static bool hx509_rsa_field_valid(const uint8_t *field,size_t length)
{
    if(length>HPSS_MAX_KEY_BYTES)
    {
        return false;
    }
    if((field==NULL) && (length!=0))
    {
        return false;
    }
    return true;
}

static bool hx509_sign_rsa_private(size_t bits,const hx509_private_key_t *key,const uint8_t *input,uint8_t *output)
{
    if(!hx509_rsa_field_valid(key->rsa_n,key->rsa_n_length)
            || !hx509_rsa_field_valid(key->rsa_d,key->rsa_d_length)
            || !hx509_rsa_field_valid(key->rsa_p,key->rsa_p_length)
            || !hx509_rsa_field_valid(key->rsa_q,key->rsa_q_length)
            || !hx509_rsa_field_valid(key->rsa_dp,key->rsa_dp_length)
            || !hx509_rsa_field_valid(key->rsa_dq,key->rsa_dq_length)
            || !hx509_rsa_field_valid(key->rsa_qinv,key->rsa_qinv_length))
    {
        return false;
    }
    bool use_crt=(key->rsa_p!=NULL) && (key->rsa_p_length>0)
                 && (key->rsa_q!=NULL) && (key->rsa_q_length>0)
                 && (key->rsa_dp!=NULL) && (key->rsa_dp_length>0)
                 && (key->rsa_dq!=NULL) && (key->rsa_dq_length>0)
                 && (key->rsa_qinv!=NULL) && (key->rsa_qinv_length>0);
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
            huint1024_load_be(&crt_key.p,key->rsa_p,key->rsa_p_length);
            huint1024_load_be(&crt_key.q,key->rsa_q,key->rsa_q_length);
            huint1024_load_be(&crt_key.dp,key->rsa_dp,key->rsa_dp_length);
            huint1024_load_be(&crt_key.dq,key->rsa_dq,key->rsa_dq_length);
            huint1024_load_be(&crt_key.qinv,key->rsa_qinv,key->rsa_qinv_length);
            ok=hrsa1024_encipher_crt(crt_ctx,output,input,&crt_key);
            hsecure_zero(&crt_key,sizeof(crt_key));
        }
        break;
        case 2048:
        {
            hrsa2048_private_key_crt_t crt_key;
            memset(&crt_key,0,sizeof(crt_key));
            huint2048_load_be(&crt_key.p,key->rsa_p,key->rsa_p_length);
            huint2048_load_be(&crt_key.q,key->rsa_q,key->rsa_q_length);
            huint2048_load_be(&crt_key.dp,key->rsa_dp,key->rsa_dp_length);
            huint2048_load_be(&crt_key.dq,key->rsa_dq,key->rsa_dq_length);
            huint2048_load_be(&crt_key.qinv,key->rsa_qinv,key->rsa_qinv_length);
            ok=hrsa2048_encipher_crt(crt_ctx,output,input,&crt_key);
            hsecure_zero(&crt_key,sizeof(crt_key));
        }
        break;
        case 3072:
        {
            hrsa3072_private_key_crt_t crt_key;
            memset(&crt_key,0,sizeof(crt_key));
            huint3072_load_be(&crt_key.p,key->rsa_p,key->rsa_p_length);
            huint3072_load_be(&crt_key.q,key->rsa_q,key->rsa_q_length);
            huint3072_load_be(&crt_key.dp,key->rsa_dp,key->rsa_dp_length);
            huint3072_load_be(&crt_key.dq,key->rsa_dq,key->rsa_dq_length);
            huint3072_load_be(&crt_key.qinv,key->rsa_qinv,key->rsa_qinv_length);
            ok=hrsa3072_encipher_crt(crt_ctx,output,input,&crt_key);
            hsecure_zero(&crt_key,sizeof(crt_key));
        }
        break;
        case 4096:
        {
            hrsa4096_private_key_crt_t crt_key;
            memset(&crt_key,0,sizeof(crt_key));
            huint4096_load_be(&crt_key.p,key->rsa_p,key->rsa_p_length);
            huint4096_load_be(&crt_key.q,key->rsa_q,key->rsa_q_length);
            huint4096_load_be(&crt_key.dp,key->rsa_dp,key->rsa_dp_length);
            huint4096_load_be(&crt_key.dq,key->rsa_dq,key->rsa_dq_length);
            huint4096_load_be(&crt_key.qinv,key->rsa_qinv,key->rsa_qinv_length);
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
        hrsa1024_context_t ctx;
        hrsa1024_private_key_load_n(&rsa_key,key->rsa_n,key->rsa_n_length);
        hrsa1024_private_key_load_d(&rsa_key,key->rsa_d,key->rsa_d_length);
        bool ok=hrsa1024_encipher(&ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 2048:
    {
        hrsa2048_private_key_t rsa_key;
        hrsa2048_context_t ctx;
        hrsa2048_private_key_load_n(&rsa_key,key->rsa_n,key->rsa_n_length);
        hrsa2048_private_key_load_d(&rsa_key,key->rsa_d,key->rsa_d_length);
        bool ok=hrsa2048_encipher(&ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 3072:
    {
        hrsa3072_private_key_t rsa_key;
        hrsa3072_context_t ctx;
        hrsa3072_private_key_load_n(&rsa_key,key->rsa_n,key->rsa_n_length);
        hrsa3072_private_key_load_d(&rsa_key,key->rsa_d,key->rsa_d_length);
        bool ok=hrsa3072_encipher(&ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    case 4096:
    {
        hrsa4096_private_key_t rsa_key;
        hrsa4096_context_t ctx;
        hrsa4096_private_key_load_n(&rsa_key,key->rsa_n,key->rsa_n_length);
        hrsa4096_private_key_load_d(&rsa_key,key->rsa_d,key->rsa_d_length);
        bool ok=hrsa4096_encipher(&ctx,output,input,&rsa_key);
        hsecure_zero(&rsa_key,sizeof(rsa_key));
        return ok;
    }
    default:
        break;
    }
    return false;
}

static size_t hx509_rsa_bits(const uint8_t *n,size_t n_length)
{
    size_t offset=0;
    while((offset<n_length) && (n[offset]==0))
    {
        offset++;
    }
    size_t length=n_length-offset;
    if((length==128) || (length==256) || (length==384) || (length==512))
    {
        return length*8;
    }
    return 0;
}

static size_t hx509_digest_info_build(hx509_digest_algorithm_t digest,const uint8_t *hash,size_t hash_length,uint8_t *output,size_t output_capacity)
{
    uint8_t oid[16];
    size_t oid_length=sizeof(oid);
    if(!hx509_digest_oid_get(digest,oid,&oid_length))
    {
        return 0;
    }
    size_t algorithm_length=2+oid_length+2;
    size_t content_length=2+algorithm_length+2+hash_length;
    if((content_length>127) || ((content_length+2)>output_capacity))
    {
        return 0;
    }
    uint8_t *current=output;
    *current++=0x30;
    *current++=(uint8_t)content_length;
    *current++=0x30;
    *current++=(uint8_t)algorithm_length;
    *current++=0x06;
    *current++=(uint8_t)oid_length;
    memcpy(current,oid,oid_length);
    current+=oid_length;
    *current++=0x05;
    *current++=0x00;
    *current++=0x04;
    *current++=(uint8_t)hash_length;
    memcpy(current,hash,hash_length);
    current+=hash_length;
    if((size_t)(current-output)!=(content_length+2))
    {
        return 0;
    }
    return content_length+2;
}

static bool hx509_tbs_sign_rsa_pkcs1(hx509_digest_algorithm_t digest,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    uint8_t hash[64];
    size_t hash_length=0;
    if(!hx509_digest_compute(digest,tbs,tbs_length,hash,&hash_length))
    {
        return false;
    }
    uint8_t digest_info[96];
    size_t digest_info_length=hx509_digest_info_build(digest,hash,hash_length,digest_info,sizeof(digest_info));
    if(digest_info_length==0)
    {
        return false;
    }
    size_t bits=hx509_rsa_bits(key->rsa_n,key->rsa_n_length);
    if(bits==0)
    {
        return false;
    }
    size_t key_bytes=bits/8;
    if(*signature_length<key_bytes)
    {
        return false;
    }
    uint8_t data_block[512];
    if(!hpkcs1_padding(data_block,key_bytes,digest_info,digest_info_length,HPKCS1_BT_TYPE_1))
    {
        return false;
    }
    if(!hx509_sign_rsa_private(bits,key,data_block,signature))
    {
        return false;
    }
    *signature_length=key_bytes;
    return true;
}

static hpss_hash_algorithm_t hx509_pss_hash(hpss_hash_algorithm_t hash)
{
    if(hash==0)
    {
        return HPSS_HASH_SHA256;
    }
    return hash;
}

static bool hx509_tbs_sign_rsa_pss(const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    size_t bits=hx509_rsa_bits(key->rsa_n,key->rsa_n_length);
    if((bits==0)
            || (signature_length==NULL)
            || !hx509_rsa_field_valid(key->rsa_n,key->rsa_n_length)
            || !hx509_rsa_field_valid(key->rsa_d,key->rsa_d_length)
            || !hx509_rsa_field_valid(key->rsa_p,key->rsa_p_length)
            || !hx509_rsa_field_valid(key->rsa_q,key->rsa_q_length)
            || !hx509_rsa_field_valid(key->rsa_dp,key->rsa_dp_length)
            || !hx509_rsa_field_valid(key->rsa_dq,key->rsa_dq_length)
            || !hx509_rsa_field_valid(key->rsa_qinv,key->rsa_qinv_length)
            || (key->rsa_n_length==0) || (key->rsa_d_length==0))
    {
        if(signature_length!=NULL)
        {
            *signature_length=0;
        }
        return false;
    }
    size_t key_bytes=bits/8;
    if(*signature_length<key_bytes)
    {
        *signature_length=0;
        return false;
    }
    hpss_hash_algorithm_t hash=hx509_pss_hash(key->pss_hash);
    hpss_hash_algorithm_t mgf1_hash=(key->pss_mgf1_hash==0)?hash:key->pss_mgf1_hash;
    size_t salt_length=key->pss_salt_length;
    if(salt_length==0)
    {
        salt_length=hpss_hash_length(hash);
    }
    if(salt_length>HPSS_MAX_SALT_BYTES)
    {
        *signature_length=0;
        return false;
    }
    hpss_key_t pss_key;
    memset(&pss_key,0,sizeof(pss_key));
    memcpy(pss_key.n,key->rsa_n,key->rsa_n_length);
    pss_key.n_length=key->rsa_n_length;
    memcpy(pss_key.d,key->rsa_d,key->rsa_d_length);
    pss_key.d_length=key->rsa_d_length;
    if((key->rsa_p!=NULL) && (key->rsa_q!=NULL) && (key->rsa_dp!=NULL) && (key->rsa_dq!=NULL) && (key->rsa_qinv!=NULL)
            && (key->rsa_p_length>0) && (key->rsa_q_length>0) && (key->rsa_dp_length>0) && (key->rsa_dq_length>0) && (key->rsa_qinv_length>0))
    {
        memcpy(pss_key.p,key->rsa_p,key->rsa_p_length);
        pss_key.p_length=key->rsa_p_length;
        memcpy(pss_key.q,key->rsa_q,key->rsa_q_length);
        pss_key.q_length=key->rsa_q_length;
        memcpy(pss_key.dp,key->rsa_dp,key->rsa_dp_length);
        pss_key.dp_length=key->rsa_dp_length;
        memcpy(pss_key.dq,key->rsa_dq,key->rsa_dq_length);
        pss_key.dq_length=key->rsa_dq_length;
        memcpy(pss_key.qinv,key->rsa_qinv,key->rsa_qinv_length);
        pss_key.qinv_length=key->rsa_qinv_length;
    }
    uint8_t salt[HPSS_MAX_SALT_BYTES];
    if(hgetrandom(salt,salt_length,0) != (hgetrandom_ssize_t)salt_length)
    {
        hsecure_zero(salt,sizeof(salt));
        hsecure_zero(&pss_key,sizeof(pss_key));
        *signature_length=0;
        return false;
    }
    hpss_context_t *ctx=hpss_context_create();
    if(ctx==NULL)
    {
        hsecure_zero(salt,sizeof(salt));
        hsecure_zero(&pss_key,sizeof(pss_key));
        *signature_length=0;
        return false;
    }
    bool ok=hpss_sign_with_salt_ex(ctx,hash,mgf1_hash,tbs,tbs_length,&pss_key,salt,salt_length,signature,signature_length);
    hpss_context_destroy(ctx);
    hsecure_zero(salt,sizeof(salt));
    hsecure_zero(&pss_key,sizeof(pss_key));
    return ok;
}

static bool hx509_tbs_sign_ecdsa(hx509_signature_algorithm_t algorithm,hx509_digest_algorithm_t digest,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    uint8_t hash[64];
    size_t hash_length=0;
    if(!hx509_digest_compute(digest,tbs,tbs_length,hash,&hash_length))
    {
        return false;
    }
    size_t bytes=0;
    switch(key->ec_curve)
    {
    case HX509_EC_CURVE_P224:
        bytes=28;
        break;
    case HX509_EC_CURVE_P256:
    case HX509_EC_CURVE_SECP256K1:
    case HX509_EC_CURVE_BRAINPOOL_P256R1:
        bytes=32;
        break;
    case HX509_EC_CURVE_P384:
    case HX509_EC_CURVE_BRAINPOOL_P384R1:
        bytes=48;
        break;
    case HX509_EC_CURVE_P521:
        bytes=66;
        break;
    case HX509_EC_CURVE_BRAINPOOL_P512R1:
        bytes=64;
        break;
    default:
        return false;
    }
    if((key->ec_private_key_length==0) || (key->ec_private_key_length>bytes))
    {
        return false;
    }
    uint8_t private_key[66];
    uint8_t hash_buffer[66];
    memset(private_key,0,sizeof(private_key));
    memset(hash_buffer,0,sizeof(hash_buffer));
    memcpy(&private_key[bytes-key->ec_private_key_length],key->ec_private_key,key->ec_private_key_length);
    if(hash_length>=bytes)
    {
        memcpy(hash_buffer,hash,bytes);
    }
    else
    {
        memcpy(&hash_buffer[bytes-hash_length],hash,hash_length);
    }
    uint8_t raw_signature[132];
    int result=0;
    switch(key->ec_curve)
    {
    case HX509_EC_CURVE_P224:
        result=hecdsa224_sign(&hecdsa224_curve_secp224r1,private_key,hash_buffer,raw_signature);
        break;
    case HX509_EC_CURVE_P256:
        result=hecdsa256_sign(&hecdsa256_curve_secp256r1,private_key,hash_buffer,raw_signature);
        break;
    case HX509_EC_CURVE_P384:
        result=hecdsa384_sign(&hecdsa384_curve_secp384r1,private_key,hash_buffer,raw_signature);
        break;
    case HX509_EC_CURVE_P521:
        result=hecdsa521_sign(&hecdsa521_curve_secp521r1,private_key,hash_buffer,raw_signature);
        break;
    case HX509_EC_CURVE_SECP256K1:
        result=hecdsa256_sign(&hecdsa256_curve_secp256k1,private_key,hash_buffer,raw_signature);
        break;
    case HX509_EC_CURVE_BRAINPOOL_P256R1:
        result=hecdsa256_sign(&hecdsa256_curve_brainpoolP256r1,private_key,hash_buffer,raw_signature);
        break;
    case HX509_EC_CURVE_BRAINPOOL_P384R1:
        result=hecdsa384_sign(&hecdsa384_curve_brainpoolP384r1,private_key,hash_buffer,raw_signature);
        break;
    case HX509_EC_CURVE_BRAINPOOL_P512R1:
        result=hecdsa512_sign(&hecdsa512_curve_brainpoolP512r1,private_key,hash_buffer,raw_signature);
        break;
    default:
        break;
    }
    (void)algorithm;
    bool ok=false;
    if(result)
    {
        size_t der_length=*signature_length;
        if(hdsa_signature_to_der(raw_signature,bytes*2,signature,&der_length))
        {
            *signature_length=der_length;
            ok=true;
        }
    }
    hsecure_zero(private_key,sizeof(private_key));
    hsecure_zero(hash_buffer,sizeof(hash_buffer));
    hsecure_zero(raw_signature,sizeof(raw_signature));
    return ok;
}

static bool hx509_tbs_sign_eddsa(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if(algorithm==HX509_SIGNATURE_ALGORITHM_ED25519)
    {
        if((key->eddsa_secret_length!=HED25519_EDSIGN_SECRET_KEY_SIZE) || (*signature_length<HED25519_EDSIGN_SIGNATURE_SIZE))
        {
            return false;
        }
        hed25519_edsign_public_key_t public_key;
        hed25519_edsign_sec_to_pub(NULL,public_key,key->eddsa_secret);
        hed25519_edsign_sign(signature,NULL,public_key,key->eddsa_secret,tbs,tbs_length);
        *signature_length=HED25519_EDSIGN_SIGNATURE_SIZE;
        return true;
    }
    if((key->eddsa_secret_length!=HED448_SECRET_KEY_SIZE) || (*signature_length<HED448_SIGNATURE_SIZE))
    {
        return false;
    }
    hed448_context_t ctx;
    hed448_public_key_t public_key;
    memset(&ctx,0,sizeof(ctx));
    hed448_sec_to_pub(&ctx,public_key,key->eddsa_secret);
    hed448_sign(&ctx,signature,public_key,key->eddsa_secret,tbs,tbs_length);
    *signature_length=HED448_SIGNATURE_SIZE;
    return true;
}

static bool hx509_tbs_sign_sm2(const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if((key->sm2_private_key_length!=HSM2_BYTES) || (*signature_length<HSM2_SIGNATURE_SIZE))
    {
        return false;
    }
    hsm2_public_key_t public_key;
    hsm2_signature_t raw_signature;
    if(!hsm2_public_key_from_private(&hsm2_curve_sm2,public_key,key->sm2_private_key))
    {
        return false;
    }
    if(!hsm2_sign(&hsm2_curve_sm2,key->sm2_private_key,NULL,0,tbs,tbs_length,raw_signature))
    {
        return false;
    }
    size_t der_length=*signature_length;
    if(!hdsa_signature_to_der(raw_signature,HSM2_SIGNATURE_SIZE,signature,&der_length))
    {
        return false;
    }
    *signature_length=der_length;
    return true;
}

static bool hx509_tbs_sign_pq(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    const uint8_t *secret_key=NULL;
    size_t secret_key_length=0;
    size_t pq_signature_length=0;
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
        secret_key=key->ml_dsa_secret;
        secret_key_length=key->ml_dsa_secret_length;
        pq_signature_length=HMLDSA44_SIGNATURE_BYTES;
        if(secret_key_length!=HMLDSA44_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
        secret_key=key->ml_dsa_secret;
        secret_key_length=key->ml_dsa_secret_length;
        pq_signature_length=HMLDSA65_SIGNATURE_BYTES;
        if(secret_key_length!=HMLDSA65_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        secret_key=key->ml_dsa_secret;
        secret_key_length=key->ml_dsa_secret_length;
        pq_signature_length=HMLDSA87_SIGNATURE_BYTES;
        if(secret_key_length!=HMLDSA87_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHA2_128S_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHA2_128S_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHA2_128F_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHA2_128F_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHA2_192S_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHA2_192S_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHA2_192F_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHA2_192F_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHA2_256S_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHA2_256S_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHA2_256F_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHA2_256F_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHAKE_128S_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHAKE_128S_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHAKE_128F_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHAKE_192S_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHAKE_192S_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHAKE_192F_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHAKE_192F_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHAKE_256S_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHAKE_256S_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        secret_key=key->slh_dsa_secret;
        secret_key_length=key->slh_dsa_secret_length;
        pq_signature_length=HSLHDSA_SHAKE_256F_SIGNATURE_BYTES;
        if(secret_key_length!=HSLHDSA_SHAKE_256F_SECRET_KEY_BYTES)
        {
            return false;
        }
        break;
    default:
        return false;
    }
    if((secret_key==NULL) || (signature==NULL) || (signature_length==NULL) || (*signature_length<pq_signature_length))
    {
        return false;
    }
    bool ok=false;
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
        ok=hmldsa44_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
        ok=hmldsa65_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        ok=hmldsa87_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        ok=hslhdsa_sha2_128s_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        ok=hslhdsa_sha2_128f_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
        ok=hslhdsa_sha2_192s_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
        ok=hslhdsa_sha2_192f_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
        ok=hslhdsa_sha2_256s_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
        ok=hslhdsa_sha2_256f_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
        ok=hslhdsa_shake_128s_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        ok=hslhdsa_shake_128f_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
        ok=hslhdsa_shake_192s_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
        ok=hslhdsa_shake_192f_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
        ok=hslhdsa_shake_256s_sign(signature,tbs,tbs_length,secret_key);
        break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        ok=hslhdsa_shake_256f_sign(signature,tbs,tbs_length,secret_key);
        break;
    default:
        break;
    }
    if(ok)
    {
        *signature_length=pq_signature_length;
    }
    return ok;
}

static bool hx509_tbs_sign_dsa(hx509_digest_algorithm_t digest,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    uint8_t hash[64];
    size_t hash_length=0;
    if((key->dsa_key==NULL) || !hx509_digest_compute(digest,tbs,tbs_length,hash,&hash_length))
    {
        return false;
    }
    hdsa_context_t *ctx=hdsa_context_create();
    if(ctx==NULL)
    {
        return false;
    }
    uint8_t raw_signature[HDSA_SIGNATURE_SIZE];
    size_t raw_signature_length=sizeof(raw_signature);
    bool ok=hdsa_sign(ctx,key->dsa_key,hash,hash_length,raw_signature,&raw_signature_length);
    hdsa_context_destroy(ctx);
    if(!ok)
    {
        return false;
    }
    size_t der_length=*signature_length;
    if(!hdsa_signature_to_der(raw_signature,raw_signature_length,signature,&der_length))
    {
        return false;
    }
    *signature_length=der_length;
    return true;
}

static uint32_t hx509_sign_hss_load_u32(const uint8_t *data)
{
    return ((uint32_t)data[0]<<24)|((uint32_t)data[1]<<16)|((uint32_t)data[2]<<8)|(uint32_t)data[3];
}

/*
 * 从HSS私钥编码推导签名长度。HSS私钥编码为:
 * u32层数,随后各级为u32 LMS类型||u32 LM-OTS类型||SEED(n)||I(16)||q(4),
 * 再依次为各级(非根)的LMS公钥,最后为各级(非底层)的LMS签名。
 */
static bool hx509_hss_private_signature_size(const uint8_t *private_key,size_t private_key_length,size_t *signature_length)
{
    if((private_key==NULL) || (signature_length==NULL) || (private_key_length<4))
    {
        return false;
    }
    size_t levels=hx509_sign_hss_load_u32(private_key);
    if((levels==0) || (levels>HLMS_MAX_LEVELS))
    {
        return false;
    }
    size_t offset=4;
    size_t total=4;
    size_t public_key_lengths[HLMS_MAX_LEVELS];
    size_t signature_lengths[HLMS_MAX_LEVELS];
    for(size_t i=0; i<levels; i++)
    {
        if((offset+8)>private_key_length)
        {
            return false;
        }
        hlms_params_t params;
        if(!hlms_params_init(&params,hx509_sign_hss_load_u32(&private_key[offset]),hx509_sign_hss_load_u32(&private_key[offset+4])))
        {
            return false;
        }
        size_t public_key_length=hlms_public_key_size(&params);
        size_t lms_signature_length=hlms_signature_size(&params);
        if((public_key_length<24) || (lms_signature_length==0))
        {
            return false;
        }
        size_t hash_length=public_key_length-24;
        size_t level_record_length=8+hash_length+16+4;
        if((offset+level_record_length)>private_key_length)
        {
            return false;
        }
        offset+=level_record_length;
        public_key_lengths[i]=public_key_length;
        signature_lengths[i]=lms_signature_length;
        total+=lms_signature_length;
    }
    for(size_t i=1; i<levels; i++)
    {
        if((offset+public_key_lengths[i])>private_key_length)
        {
            return false;
        }
        offset+=public_key_lengths[i];
        total+=public_key_lengths[i];
    }
    for(size_t i=0; (i+1)<levels; i++)
    {
        if((offset+signature_lengths[i])>private_key_length)
        {
            return false;
        }
        offset+=signature_lengths[i];
    }
    if(offset!=private_key_length)
    {
        return false;
    }
    *signature_length=total;
    return true;
}

static bool hx509_tbs_sign_hss(const uint8_t *tbs,size_t tbs_length,uint8_t *hss_private_key,size_t hss_private_key_length,uint8_t *signature,size_t *signature_length)
{
    if((hss_private_key==NULL) || (hss_private_key_length==0) || (signature_length==NULL))
    {
        return false;
    }
    size_t expected_signature_length=0;
    if(!hx509_hss_private_signature_size(hss_private_key,hss_private_key_length,&expected_signature_length))
    {
        return false;
    }
    if(*signature_length<expected_signature_length)
    {
        return false;
    }
    /*
     * HSS/LMS为有状态签名算法:直接使用调用方的私钥,由hhss_sign写回底层叶序号。
     */
    bool ok=hhss_sign(signature,expected_signature_length,tbs,tbs_length,hss_private_key,hss_private_key_length);
    if(ok)
    {
        *signature_length=expected_signature_length;
    }
    return ok;
}

bool hx509_tbs_sign(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if((key==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    if(tbs==NULL)
    {
        if(tbs_length!=0)
        {
            return false;
        }
        tbs=(const uint8_t *)"";
    }
    hx509_digest_algorithm_t digest=hx509_signature_digest_from_algorithm(algorithm);
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3:
        return hx509_tbs_sign_rsa_pkcs1(digest,tbs,tbs_length,key,signature,signature_length);
    case HX509_SIGNATURE_ALGORITHM_RSA_PSS:
        return hx509_tbs_sign_rsa_pss(tbs,tbs_length,key,signature,signature_length);
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
        return hx509_tbs_sign_ecdsa(algorithm,digest,tbs,tbs_length,key,signature,signature_length);
    case HX509_SIGNATURE_ALGORITHM_ED25519:
    case HX509_SIGNATURE_ALGORITHM_ED448:
        return hx509_tbs_sign_eddsa(algorithm,tbs,tbs_length,key,signature,signature_length);
    case HX509_SIGNATURE_ALGORITHM_SM2_SM3:
        return hx509_tbs_sign_sm2(tbs,tbs_length,key,signature,signature_length);
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512:
        return hx509_tbs_sign_dsa(digest,tbs,tbs_length,key,signature,signature_length);
    case HX509_SIGNATURE_ALGORITHM_HSS_LMS:
        /*
         * HSS/LMS签名会更新私钥中的叶序号,本接口接收只读私钥,无法安全地
         * 持久化状态。为避免叶节点重用,必须使用hx509_tbs_sign_stateful。
         */
        return false;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        return hx509_tbs_sign_pq(algorithm,tbs,tbs_length,key,signature,signature_length);
    default:
        break;
    }
    return false;
}

bool hx509_tbs_sign_stateful(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if((key==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    if(tbs==NULL)
    {
        if(tbs_length!=0)
        {
            return false;
        }
        tbs=(const uint8_t *)"";
    }
    if(algorithm==HX509_SIGNATURE_ALGORITHM_HSS_LMS)
    {
        /*
         * 直接使用调用方的私钥,hhss_sign成功后写回底层叶序号。
         * 调用方必须保证key->hss_private_key指向可写缓冲区。
         */
        return hx509_tbs_sign_hss(tbs,tbs_length,(uint8_t *)key->hss_private_key,key->hss_private_key_length,signature,signature_length);
    }
    return hx509_tbs_sign(algorithm,tbs,tbs_length,key,signature,signature_length);
}
