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

static bool hx509_rsa_field_normalize(const uint8_t *field,size_t length,size_t key_bytes,const uint8_t **normalized,size_t *normalized_length)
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
    if((effective_length==0) || (effective_length>key_bytes))
    {
        return false;
    }
    *normalized=&field[offset];
    *normalized_length=effective_length;
    return true;
}

static bool hx509_rsa_private_key_analyze(const hx509_private_key_t *key,size_t *bits,size_t *key_bytes,size_t *mod_bits)
{
    if((key==NULL) || (bits==NULL) || (key_bytes==NULL) || (mod_bits==NULL))
    {
        return false;
    }
    if((key->rsa_n==NULL) || (key->rsa_n_length==0))
    {
        return false;
    }
    size_t offset=0;
    while((offset<key->rsa_n_length) && (key->rsa_n[offset]==0))
    {
        offset++;
    }
    size_t normalized_length=key->rsa_n_length-offset;
    if((normalized_length==0) || (normalized_length>(SIZE_MAX/8)))
    {
        return false;
    }
    const uint8_t *normalized_n=&key->rsa_n[offset];
    size_t top_bits=0;
    uint8_t top=normalized_n[0];
    while(top!=0)
    {
        top>>=1;
        top_bits++;
    }
    if(top_bits==0)
    {
        return false;
    }
    size_t real_mod_bits=(normalized_length-1)*8+top_bits;
    if(real_mod_bits==0)
    {
        return false;
    }
    size_t kb=normalized_length;
    const uint8_t *normalized_field=NULL;
    size_t normalized_field_length=0;
    if(!hx509_rsa_field_normalize(key->rsa_n,key->rsa_n_length,kb,&normalized_field,&normalized_field_length)
            || (normalized_field_length!=kb)
            || !hx509_rsa_field_normalize(key->rsa_e,key->rsa_e_length,kb,&normalized_field,&normalized_field_length)
            || !hx509_rsa_field_normalize(key->rsa_d,key->rsa_d_length,kb,&normalized_field,&normalized_field_length)
            || !hx509_rsa_field_normalize(key->rsa_p,key->rsa_p_length,kb,&normalized_field,&normalized_field_length)
            || !hx509_rsa_field_normalize(key->rsa_q,key->rsa_q_length,kb,&normalized_field,&normalized_field_length)
            || !hx509_rsa_field_normalize(key->rsa_dp,key->rsa_dp_length,kb,&normalized_field,&normalized_field_length)
            || !hx509_rsa_field_normalize(key->rsa_dq,key->rsa_dq_length,kb,&normalized_field,&normalized_field_length)
            || !hx509_rsa_field_normalize(key->rsa_qinv,key->rsa_qinv_length,kb,&normalized_field,&normalized_field_length))
    {
        return false;
    }
    *bits=kb*8;
    *key_bytes=kb;
    *mod_bits=real_mod_bits;
    return true;
}

static bool hx509_rsa_private_use_crt(const hx509_private_key_t *key)
{
    return (key->rsa_p!=NULL) && (key->rsa_p_length>0)
           && (key->rsa_q!=NULL) && (key->rsa_q_length>0)
           && (key->rsa_dp!=NULL) && (key->rsa_dp_length>0)
           && (key->rsa_dq!=NULL) && (key->rsa_dq_length>0)
           && (key->rsa_qinv!=NULL) && (key->rsa_qinv_length>0);
}

static bool hx509_sign_rsa_private(size_t bits,const hx509_private_key_t *key,const uint8_t *input,uint8_t *output)
{
    if((key==NULL) || (input==NULL) || (output==NULL) || (bits==0) || (bits>(SIZE_MAX/8)))
    {
        return false;
    }
    size_t key_bytes=bits/8;
    if((key_bytes==0) || (hrsa_key_bytes(bits)!=key_bytes))
    {
        return false;
    }
    const uint8_t *n=NULL;
    size_t n_length=0;
    const uint8_t *e=NULL;
    size_t e_length=0;
    const uint8_t *d=NULL;
    size_t d_length=0;
    const uint8_t *p=NULL;
    size_t p_length=0;
    const uint8_t *q=NULL;
    size_t q_length=0;
    const uint8_t *dp=NULL;
    size_t dp_length=0;
    const uint8_t *dq=NULL;
    size_t dq_length=0;
    const uint8_t *qinv=NULL;
    size_t qinv_length=0;
    if(!hx509_rsa_field_normalize(key->rsa_n,key->rsa_n_length,key_bytes,&n,&n_length)
            || (n_length!=key_bytes)
            || !hx509_rsa_field_normalize(key->rsa_e,key->rsa_e_length,key_bytes,&e,&e_length)
            || !hx509_rsa_field_normalize(key->rsa_d,key->rsa_d_length,key_bytes,&d,&d_length)
            || !hx509_rsa_field_normalize(key->rsa_p,key->rsa_p_length,key_bytes,&p,&p_length)
            || !hx509_rsa_field_normalize(key->rsa_q,key->rsa_q_length,key_bytes,&q,&q_length)
            || !hx509_rsa_field_normalize(key->rsa_dp,key->rsa_dp_length,key_bytes,&dp,&dp_length)
            || !hx509_rsa_field_normalize(key->rsa_dq,key->rsa_dq_length,key_bytes,&dq,&dq_length)
            || !hx509_rsa_field_normalize(key->rsa_qinv,key->rsa_qinv_length,key_bytes,&qinv,&qinv_length))
    {
        return false;
    }
    if((n==NULL) || (n_length!=key_bytes))
    {
        return false;
    }
    bool use_crt=(p_length>0) && (q_length>0) && (dp_length>0) && (dq_length>0) && (qinv_length>0);
    if(use_crt)
    {
        size_t crt_size=hrsa_private_key_crt_size(bits);
        if(crt_size==0)
        {
            return false;
        }
        void *key_buffer=hmalloc(crt_size);
        if(key_buffer==NULL)
        {
            return false;
        }
        bool ok=false;
        hrsa_private_key_crt_t *crt_key=hrsa_private_key_crt_init(key_buffer,crt_size,bits);
        if(crt_key!=NULL)
        {
            static const uint8_t h_one[]={0x01};
            hrsa_private_key_crt_load_n(crt_key,n,n_length);
            if(e_length>0)
            {
                hrsa_private_key_crt_load_e(crt_key,e,e_length);
            }
            else
            {
                hrsa_private_key_crt_load_e(crt_key,h_one,sizeof(h_one));
            }
            if(d_length>0)
            {
                hrsa_private_key_crt_load_d(crt_key,d,d_length);
            }
            else
            {
                hrsa_private_key_crt_load_d(crt_key,h_one,sizeof(h_one));
            }
            hrsa_private_key_crt_load_p(crt_key,p,p_length);
            hrsa_private_key_crt_load_q(crt_key,q,q_length);
            hrsa_private_key_crt_load_dp(crt_key,dp,dp_length);
            hrsa_private_key_crt_load_dq(crt_key,dq,dq_length);
            hrsa_private_key_crt_load_qinv(crt_key,qinv,qinv_length);
            if(hrsa_private_key_crt_is_ok(crt_key))
            {
                hrsa_crt_context_t *crt_ctx=hrsa_crt_context_create_for_bits(bits);
                if(crt_ctx!=NULL)
                {
                    ok=hrsa_encipher_crt(crt_ctx,output,input,crt_key);
                    hrsa_crt_context_destroy(crt_ctx);
                }
            }
        }
        hsecure_zero(key_buffer,crt_size);
        hfree(key_buffer);
        return ok;
    }
    if(d_length==0)
    {
        return false;
    }
    size_t private_size=hrsa_private_key_size(bits);
    size_t context_size=hrsa_context_size(bits);
    if((private_size==0) || (context_size==0))
    {
        return false;
    }
    void *key_buffer=hmalloc(private_size);
    void *context_buffer=hmalloc(context_size);
    bool ok=false;
    if((key_buffer!=NULL) && (context_buffer!=NULL))
    {
        hrsa_private_key_t *private_key=hrsa_private_key_init(key_buffer,private_size,bits);
        hrsa_context_t *ctx=hrsa_context_init(context_buffer,context_size,bits);
        if((private_key!=NULL) && (ctx!=NULL))
        {
            hrsa_private_key_load_n(private_key,n,n_length);
            hrsa_private_key_load_d(private_key,d,d_length);
            if(hrsa_private_key_is_ok(private_key))
            {
                ok=hrsa_encipher(ctx,output,input,private_key);
            }
        }
    }
    if(key_buffer!=NULL)
    {
        hsecure_zero(key_buffer,private_size);
        hfree(key_buffer);
    }
    if(context_buffer!=NULL)
    {
        hsecure_zero(context_buffer,context_size);
        hfree(context_buffer);
    }
    return ok;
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
    if((signature==NULL) || (signature_length==NULL) || (key==NULL))
    {
        return false;
    }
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
    size_t bits=0;
    size_t key_bytes=0;
    size_t mod_bits=0;
    if(!hx509_rsa_private_key_analyze(key,&bits,&key_bytes,&mod_bits))
    {
        return false;
    }
    if(*signature_length<key_bytes)
    {
        return false;
    }
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    if(data_block==NULL)
    {
        return false;
    }
    bool ok=false;
    if(hpkcs1_padding(data_block,key_bytes,digest_info,digest_info_length,HPKCS1_BT_TYPE_1)
            && hx509_sign_rsa_private(bits,key,data_block,signature))
    {
        *signature_length=key_bytes;
        ok=true;
    }
    else
    {
        hsecure_zero(signature,key_bytes);
        *signature_length=0;
    }
    hsecure_zero(data_block,key_bytes);
    hfree(data_block);
    return ok;
}

static hpss_hash_algorithm_t hx509_pss_hash(hpss_hash_algorithm_t hash)
{
    if(hash==0)
    {
        return HPSS_HASH_SHA256;
    }
    return hash;
}

static bool hx509_tbs_sign_rsa_pss_core(const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,size_t salt_length,const uint8_t *provided_salt,bool default_salt_length,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    size_t capacity=*signature_length;
    *signature_length=0;
    if((key==NULL) || (signature==NULL))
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
    size_t bits=0;
    size_t key_bytes=0;
    size_t mod_bits=0;
    if(!hx509_rsa_private_key_analyze(key,&bits,&key_bytes,&mod_bits))
    {
        return false;
    }
    bool use_crt=hx509_rsa_private_use_crt(key);
    if(!use_crt && ((key->rsa_d==NULL) || (key->rsa_d_length==0)))
    {
        return false;
    }
    if((mod_bits<=1) || ((mod_bits-1)>(SIZE_MAX-7)))
    {
        return false;
    }
    size_t em_bits=mod_bits-1;
    size_t em_length=(em_bits+7)/8;
    if((em_length==0) || (em_length>key_bytes))
    {
        return false;
    }
    if(capacity<key_bytes)
    {
        return false;
    }
    hpss_hash_algorithm_t hash=hx509_pss_hash(key->pss_hash);
    hpss_hash_algorithm_t mgf1_hash=(key->pss_mgf1_hash==0)?hash:key->pss_mgf1_hash;
    size_t hash_length=hpss_hash_length(hash);
    size_t mgf1_length=hpss_hash_length(mgf1_hash);
    if((hash_length==0) || (mgf1_length==0) || (em_length<hash_length+2))
    {
        return false;
    }
    if(default_salt_length && (salt_length==0))
    {
        salt_length=hash_length;
    }
    if(salt_length>(em_length-hash_length-2))
    {
        return false;
    }
    hpss_dynamic_key_t pss_key;
    memset(&pss_key,0,sizeof(pss_key));
    const uint8_t *normalized=NULL;
    size_t normalized_length=0;
    if(!hx509_rsa_field_normalize(key->rsa_n,key->rsa_n_length,key_bytes,&normalized,&normalized_length)
            || (normalized_length!=key_bytes)
            || !hx509_rsa_field_normalize(key->rsa_e,key->rsa_e_length,key_bytes,&pss_key.e,&pss_key.e_length)
            || !hx509_rsa_field_normalize(key->rsa_d,key->rsa_d_length,key_bytes,&pss_key.d,&pss_key.d_length)
            || !hx509_rsa_field_normalize(key->rsa_p,key->rsa_p_length,key_bytes,&pss_key.p,&pss_key.p_length)
            || !hx509_rsa_field_normalize(key->rsa_q,key->rsa_q_length,key_bytes,&pss_key.q,&pss_key.q_length)
            || !hx509_rsa_field_normalize(key->rsa_dp,key->rsa_dp_length,key_bytes,&pss_key.dp,&pss_key.dp_length)
            || !hx509_rsa_field_normalize(key->rsa_dq,key->rsa_dq_length,key_bytes,&pss_key.dq,&pss_key.dq_length)
            || !hx509_rsa_field_normalize(key->rsa_qinv,key->rsa_qinv_length,key_bytes,&pss_key.qinv,&pss_key.qinv_length))
    {
        return false;
    }
    pss_key.n=normalized;
    pss_key.n_length=normalized_length;
    hpss_dynamic_context_t *ctx=hpss_dynamic_context_create(key_bytes);
    if(ctx==NULL)
    {
        return false;
    }
    uint8_t *random_salt=NULL;
    const uint8_t *use_salt=provided_salt;
    bool salt_ready=true;
    if((salt_length>0) && (use_salt==NULL))
    {
        random_salt=(uint8_t *)hmalloc(salt_length);
        if(random_salt==NULL)
        {
            salt_ready=false;
        }
        else if(hgetrandom(random_salt,salt_length,0)!=(hgetrandom_ssize_t)salt_length)
        {
            salt_ready=false;
        }
        else
        {
            use_salt=random_salt;
        }
    }
    bool ok=false;
    if(salt_ready)
    {
        size_t result_length=capacity;
        ok=hpss_dynamic_sign_with_salt_ex(ctx,hash,mgf1_hash,tbs,tbs_length,&pss_key,use_salt,salt_length,signature,&result_length);
        if(ok)
        {
            *signature_length=result_length;
        }
    }
    if(random_salt!=NULL)
    {
        hsecure_zero(random_salt,salt_length);
        hfree(random_salt);
    }
    hpss_dynamic_context_destroy(ctx);
    return ok;
}

static bool hx509_tbs_sign_rsa_pss(const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    if((key==NULL) || (signature==NULL))
    {
        *signature_length=0;
        return false;
    }
    return hx509_tbs_sign_rsa_pss_core(tbs,tbs_length,key,key->pss_salt_length,NULL,true,signature,signature_length);
}

bool hx509_tbs_sign_pss_ex(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    if((key!=NULL) && (key->hsm_key!=NULL))
    {
        return hx509_hsm_tbs_sign_pss_ex(algorithm,tbs,tbs_length,key,salt,salt_length,signature,signature_length)==HHSM_OK;
    }
    if(algorithm!=HX509_SIGNATURE_ALGORITHM_RSA_PSS)
    {
        *signature_length=0;
        return false;
    }
    return hx509_tbs_sign_rsa_pss_core(tbs,tbs_length,key,salt_length,salt,false,signature,signature_length);
}

static bool hx509_tbs_sign_ecdsa(hx509_signature_algorithm_t algorithm,hx509_digest_algorithm_t digest,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    uint8_t hash[64];
    size_t hash_length=0;
    if(!hx509_digest_compute(digest,tbs,tbs_length,hash,&hash_length))
    {
        return false;
    }
    const hx509_bin_curve_info_t *bin_curve=hx509_bin_curve_get(key->ec_curve);
    if(bin_curve!=NULL)
    {
        const hecdsa_bin_curve_t *curve=bin_curve->bin_curve;
        size_t bytes=curve->bytes;
        if((key->ec_private_key==NULL) || (key->ec_private_key_length==0) || (key->ec_private_key_length>bytes))
        {
            return false;
        }
        uint8_t private_key[66]= {0};
        uint8_t raw_signature[132]= {0};
        memcpy(&private_key[bytes-key->ec_private_key_length],key->ec_private_key,key->ec_private_key_length);
        bool ok=false;
        if(hecdsa_bin_sign(curve,private_key,hash,hash_length,raw_signature))
        {
            size_t der_length=*signature_length;
            if(hdsa_signature_to_der(raw_signature,bytes*2,signature,&der_length))
            {
                *signature_length=der_length;
                ok=true;
            }
        }
        hsecure_zero(private_key,sizeof(private_key));
        hsecure_zero(raw_signature,sizeof(raw_signature));
        return ok;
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

static bool hx509_tbs_sign_gost(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    bool is512=(algorithm==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512);
    const hgost_curve_t *curve=hgost_curve_get(key->gost_curve);
    if((curve==NULL) || (curve->bytes!=(is512?64u:32u))
            || (key->gost_private_key==NULL) || (key->gost_private_key_length!=curve->bytes)
            || (signature==NULL) || (signature_length==NULL) || (*signature_length<(2*curve->bytes)))
    {
        return false;
    }
    size_t bytes=curve->bytes;
    uint8_t private_key[64];
    uint8_t digest[64];
    uint8_t rs[128];
    for(size_t i=0;i<bytes;i++)
    {
        private_key[i]=key->gost_private_key[bytes-1-i];
    }
    bool ok=false;
    if((is512?hstreebog512(tbs,tbs_length,digest):hstreebog256(tbs,tbs_length,digest))==0)
    {
        ok=hgost_sign_digest(curve,private_key,digest,bytes,NULL,rs);
    }
    if(ok)
    {
        for(size_t i=0;i<bytes;i++)
        {
            signature[i]=rs[2*bytes-1-i];
            signature[bytes+i]=rs[bytes-1-i];
        }
        *signature_length=2*bytes;
    }
    hsecure_zero(private_key,sizeof(private_key));
    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(rs,sizeof(rs));
    return ok;
}

bool hx509_tbs_sign(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length)
{
    if((key==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    if(key->hsm_key!=NULL)
    {
        return hx509_hsm_tbs_sign(algorithm,tbs,tbs_length,key,signature,signature_length)==HHSM_OK;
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
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256:
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:
        return hx509_tbs_sign_gost(algorithm,tbs,tbs_length,key,signature,signature_length);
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
    if(key->hsm_key!=NULL)
    {
        return hx509_hsm_tbs_sign_stateful(algorithm,tbs,tbs_length,key,signature,signature_length)==HHSM_OK;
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
