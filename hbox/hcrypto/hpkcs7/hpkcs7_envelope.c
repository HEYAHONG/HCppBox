/***************************************************************
 * Name:      hpkcs7_envelope.c
 * Purpose:   实现hpkcs7 EnvelopedData/AuthEnvelopedData/EncryptedData结构与严格编解码
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpkcs7_internal.h"
#include "../hconstanttime.h"

static const uint8_t hpkcs7_env_oid_enveloped_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x03};
static const uint8_t hpkcs7_env_oid_auth_enveloped_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x01,0x17};
static const uint8_t hpkcs7_env_oid_encrypted_data[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x06};

static const uint8_t hpkcs7_env_oid_rsa_encryption[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
static const uint8_t hpkcs7_env_oid_rsa_oaep[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x07};
static const uint8_t hpkcs7_env_oid_rsa_kem[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x0E};
static const uint8_t hpkcs7_env_oid_mgf1[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x08};
static const uint8_t hpkcs7_env_oid_pspecified[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x09};
static const uint8_t hpkcs7_env_oid_kem_rsa[] = {0x28,0x81,0x8C,0x71,0x02,0x02,0x04};

static const uint8_t hpkcs7_env_oid_aes128_cbc[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x02};
static const uint8_t hpkcs7_env_oid_aes192_cbc[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x16};
static const uint8_t hpkcs7_env_oid_aes256_cbc[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2A};
static const uint8_t hpkcs7_env_oid_aes128_gcm[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x06};
static const uint8_t hpkcs7_env_oid_aes192_gcm[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x1A};
static const uint8_t hpkcs7_env_oid_aes256_gcm[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2E};
static const uint8_t hpkcs7_env_oid_aes128_ccm[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x07};
static const uint8_t hpkcs7_env_oid_aes192_ccm[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x1B};
static const uint8_t hpkcs7_env_oid_aes256_ccm[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2F};
static const uint8_t hpkcs7_env_oid_chacha20_poly1305[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x12};

static const uint8_t hpkcs7_env_oid_aes128_wrap[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x05};
static const uint8_t hpkcs7_env_oid_aes192_wrap[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x19};
static const uint8_t hpkcs7_env_oid_aes256_wrap[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2D};
static const uint8_t hpkcs7_env_oid_aes128_wrap_pad[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x08};
static const uint8_t hpkcs7_env_oid_aes192_wrap_pad[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x1C};
static const uint8_t hpkcs7_env_oid_aes256_wrap_pad[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x30};
static const uint8_t hpkcs7_env_oid_pbkdf2[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x05,0x0C};
static const uint8_t hpkcs7_env_oid_pwri_kek[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x09};
static const uint8_t hpkcs7_env_oid_hmac_sha1[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x07};
static const uint8_t hpkcs7_env_oid_hmac_sha224[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x08};
static const uint8_t hpkcs7_env_oid_hmac_sha256[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x09};
static const uint8_t hpkcs7_env_oid_hmac_sha384[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x0A};
static const uint8_t hpkcs7_env_oid_hmac_sha512[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x0B};
static const uint8_t hpkcs7_env_oid_hmac_sha3_224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0D};
static const uint8_t hpkcs7_env_oid_hmac_sha3_256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0E};
static const uint8_t hpkcs7_env_oid_hmac_sha3_384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0F};
static const uint8_t hpkcs7_env_oid_hmac_sha3_512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x10};

static const uint8_t hpkcs7_env_oid_ecdh_sha1[] = {0x2B,0x81,0x05,0x10,0x86,0x48,0x3F,0x00,0x02};
static const uint8_t hpkcs7_env_oid_ecdh_sha224[] = {0x2B,0x81,0x04,0x01,0x0B,0x00};
static const uint8_t hpkcs7_env_oid_ecdh_sha256[] = {0x2B,0x81,0x04,0x01,0x0B,0x01};
static const uint8_t hpkcs7_env_oid_ecdh_sha384[] = {0x2B,0x81,0x04,0x01,0x0B,0x02};
static const uint8_t hpkcs7_env_oid_ecdh_sha512[] = {0x2B,0x81,0x04,0x01,0x0B,0x03};
static const uint8_t hpkcs7_env_oid_ecdh_hkdf_sha256[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x13};
static const uint8_t hpkcs7_env_oid_ecdh_hkdf_sha384[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x14};
static const uint8_t hpkcs7_env_oid_ecdh_hkdf_sha512[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x15};
static const uint8_t hpkcs7_env_oid_dh_esdh[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x05};
static const uint8_t hpkcs7_env_oid_gost_agree256[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x06,0x01};
static const uint8_t hpkcs7_env_oid_gost_agree512[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x06,0x02};
static const uint8_t hpkcs7_env_oid_kem_agree[] = {0x2B,0x06,0x01,0x04,0x01,0x81,0xFD,0x59,0x01,0x02};
static const uint8_t hpkcs7_env_oid_hpke_agree[] = {0x2B,0x06,0x01,0x04,0x01,0x81,0xFD,0x59,0x01,0x01};

static const uint8_t hpkcs7_env_oid_ori_kem[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x0D,0x03};
static const uint8_t hpkcs7_env_oid_ml_kem_512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x04,0x01};
static const uint8_t hpkcs7_env_oid_ml_kem_768[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x04,0x02};
static const uint8_t hpkcs7_env_oid_ml_kem_1024[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x04,0x03};
static const uint8_t hpkcs7_env_oid_hkdf_sha256[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x1C};
static const uint8_t hpkcs7_env_oid_hkdf_sha384[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x1D};
static const uint8_t hpkcs7_env_oid_hkdf_sha512[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x1E};

static bool hpkcs7_env_oid_equals(const uint8_t *value,size_t value_length,const uint8_t *oid,size_t oid_length)
{
    return (value!=NULL) && (oid!=NULL) && (value_length==oid_length)
           && (memcmp(value,oid,oid_length)==0);
}

static hpkcs7_limits_t hpkcs7_env_limits(const hpkcs7_limits_t *limits)
{
    hpkcs7_limits_t effective;
    if(limits!=NULL)
    {
        effective=*limits;
    }
    else
    {
        hpkcs7_limits_init(&effective);
    }
    return effective;
}




static bool hpkcs7_env_algorithm_oid(const hpkcs7_algorithm_identifier_t *algorithm,const uint8_t *oid,size_t oid_length)
{
    return (algorithm!=NULL) && hpkcs7_env_oid_equals(algorithm->algorithm.data,algorithm->algorithm.length,oid,oid_length);
}

static hpkcs7_status_t hpkcs7_env_parameters_absent_or_null(const hpkcs7_algorithm_identifier_t *algorithm)
{
    if(!algorithm->has_parameters)
    {
        if((algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        return HPKCS7_OK;
    }
    static const uint8_t der_null[]={0x05,0x00};
    if((algorithm->parameters==NULL) || (algorithm->parameters_length!=sizeof(der_null))
            || (memcmp(algorithm->parameters,der_null,sizeof(der_null))!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parameters_absent(const hpkcs7_algorithm_identifier_t *algorithm)
{
    if(algorithm->has_parameters || (algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parameters_absent_or_null_alg(const hpkcs7_algorithm_identifier_t *algorithm)
{
    if((algorithm==NULL) || (algorithm->algorithm.data==NULL) || (algorithm->algorithm.length==0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    return hpkcs7_env_parameters_absent_or_null(algorithm);
}

static hpkcs7_status_t hpkcs7_internal_resolve_kem_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_kem_algorithm_t *kem)
{
    if((algorithm==NULL) || (kem==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    *kem=HPKCS7_KEM_ALGORITHM_NONE;
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_env_parameters_absent_or_null_alg(algorithm)!=HPKCS7_OK)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ml_kem_512,sizeof(hpkcs7_env_oid_ml_kem_512)))
    {
        *kem=HPKCS7_KEM_ALGORITHM_ML_KEM_512;
        return HPKCS7_OK;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ml_kem_768,sizeof(hpkcs7_env_oid_ml_kem_768)))
    {
        *kem=HPKCS7_KEM_ALGORITHM_ML_KEM_768;
        return HPKCS7_OK;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ml_kem_1024,sizeof(hpkcs7_env_oid_ml_kem_1024)))
    {
        *kem=HPKCS7_KEM_ALGORITHM_ML_KEM_1024;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
}

static hpkcs7_status_t hpkcs7_internal_build_kem_algorithm(hpkcs7_kem_algorithm_t kem,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if(algorithm==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    switch(kem)
    {
    case HPKCS7_KEM_ALGORITHM_ML_KEM_512:
        oid=hpkcs7_env_oid_ml_kem_512; oid_length=sizeof(hpkcs7_env_oid_ml_kem_512); break;
    case HPKCS7_KEM_ALGORITHM_ML_KEM_768:
        oid=hpkcs7_env_oid_ml_kem_768; oid_length=sizeof(hpkcs7_env_oid_ml_kem_768); break;
    case HPKCS7_KEM_ALGORITHM_ML_KEM_1024:
        oid=hpkcs7_env_oid_ml_kem_1024; oid_length=sizeof(hpkcs7_env_oid_ml_kem_1024); break;
    default:
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return hpkcs7_algorithm_identifier_set(algorithm,oid,oid_length,NULL,0U,limits);
}

static hpkcs7_status_t hpkcs7_internal_resolve_kem_kdf(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hx509_digest_algorithm_t *digest)
{
    if((algorithm==NULL) || (digest==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    *digest=HX509_DIGEST_ALGORITHM_NONE;
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_env_parameters_absent_or_null_alg(algorithm)!=HPKCS7_OK)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_hkdf_sha256,sizeof(hpkcs7_env_oid_hkdf_sha256)))
    {
        *digest=HX509_DIGEST_ALGORITHM_SHA256;
        return HPKCS7_OK;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_hkdf_sha384,sizeof(hpkcs7_env_oid_hkdf_sha384)))
    {
        *digest=HX509_DIGEST_ALGORITHM_SHA384;
        return HPKCS7_OK;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_hkdf_sha512,sizeof(hpkcs7_env_oid_hkdf_sha512)))
    {
        *digest=HX509_DIGEST_ALGORITHM_SHA512;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
}

static hpkcs7_status_t hpkcs7_internal_build_kem_kdf(hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if(algorithm==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA256:
        oid=hpkcs7_env_oid_hkdf_sha256; oid_length=sizeof(hpkcs7_env_oid_hkdf_sha256); break;
    case HX509_DIGEST_ALGORITHM_SHA384:
        oid=hpkcs7_env_oid_hkdf_sha384; oid_length=sizeof(hpkcs7_env_oid_hkdf_sha384); break;
    case HX509_DIGEST_ALGORITHM_SHA512:
        oid=hpkcs7_env_oid_hkdf_sha512; oid_length=sizeof(hpkcs7_env_oid_hkdf_sha512); break;
    default:
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return hpkcs7_algorithm_identifier_set(algorithm,oid,oid_length,NULL,0U,limits);
}

static hpkcs7_status_t hpkcs7_env_read_single_der(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits,hpkcs7_tlv_t *tlv)
{
    if((data==NULL) || (length==0) || (tlv==NULL))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow(&state,data,length,0,tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=length))
    {
        return (status==HPKCS7_OK)?HPKCS7_ERROR_TRAILING_DATA:status;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_validate_integer_nonnegative(const hpkcs7_tlv_t *tlv)
{
    if((tlv==NULL) || (tlv->value_length==0) || ((tlv->value[0]&0x80u)!=0))
    {
        return HPKCS7_ERROR_INVALID_INTEGER;
    }
    return HPKCS7_OK;
}

static size_t hpkcs7_internal_content_cipher_key_length(hpkcs7_content_cipher_t cipher)
{
    switch(cipher)
    {
    case HPKCS7_CONTENT_CIPHER_DEFAULT:
    case HPKCS7_CONTENT_CIPHER_AES128_CBC:
    case HPKCS7_CONTENT_CIPHER_AES128_GCM:
    case HPKCS7_CONTENT_CIPHER_AES128_CCM:
        return 16U;
    case HPKCS7_CONTENT_CIPHER_AES192_CBC:
    case HPKCS7_CONTENT_CIPHER_AES192_GCM:
    case HPKCS7_CONTENT_CIPHER_AES192_CCM:
        return 24U;
    case HPKCS7_CONTENT_CIPHER_AES256_CBC:
    case HPKCS7_CONTENT_CIPHER_AES256_GCM:
    case HPKCS7_CONTENT_CIPHER_AES256_CCM:
    case HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305:
        return 32U;
    default:
        return 0U;
    }
}

static bool hpkcs7_internal_content_cipher_is_aead(hpkcs7_content_cipher_t cipher)
{
    switch(cipher)
    {
    case HPKCS7_CONTENT_CIPHER_AES128_GCM:
    case HPKCS7_CONTENT_CIPHER_AES192_GCM:
    case HPKCS7_CONTENT_CIPHER_AES256_GCM:
    case HPKCS7_CONTENT_CIPHER_AES128_CCM:
    case HPKCS7_CONTENT_CIPHER_AES192_CCM:
    case HPKCS7_CONTENT_CIPHER_AES256_CCM:
    case HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305:
        return true;
    default:
        return false;
    }
}

static hpkcs7_status_t hpkcs7_env_parse_gcm_ccm_parameters(const hpkcs7_tlv_t *params,bool ccm,const hpkcs7_limits_t *limits,hpkcs7_content_cipher_params_t *result)
{
    if(!hpkcs7_tlv_is_universal(params,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,params->value,params->value_length,1);
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_tlv_t nonce;
    hpkcs7_status_t status=hpkcs7_cursor_next(&cursor,&nonce);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&nonce,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if((nonce.value_length==0) || (nonce.value_length>limits->max_iv_length) || (nonce.value_length>sizeof(result->iv)))
    {
        return (nonce.value_length>limits->max_iv_length || nonce.value_length>sizeof(result->iv))?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(ccm)
    {
        if((nonce.value_length<7U) || (nonce.value_length>13U))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if(nonce.value_length!=12U)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    memcpy(result->iv,nonce.value,nonce.value_length);
    result->iv_length=nonce.value_length;
    size_t tag_length=12U;
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t icv;
        status=hpkcs7_read_integer_tlv(&cursor,&icv);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        uint32_t value=0;
        status=hpkcs7_integer_tlv_to_u32(&icv,&value);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        tag_length=(size_t)value;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(ccm)
    {
        if((tag_length<4U) || (tag_length>16U) || ((tag_length%2U)!=0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if((tag_length<12U) || (tag_length>16U))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    result->tag_length=tag_length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_decode_cipher_oid(const hpkcs7_algorithm_identifier_t *algorithm,hpkcs7_content_cipher_t *cipher)
{
    if((algorithm==NULL) || (cipher==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes128_cbc,sizeof(hpkcs7_env_oid_aes128_cbc))) *cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes192_cbc,sizeof(hpkcs7_env_oid_aes192_cbc))) *cipher=HPKCS7_CONTENT_CIPHER_AES192_CBC;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes256_cbc,sizeof(hpkcs7_env_oid_aes256_cbc))) *cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes128_gcm,sizeof(hpkcs7_env_oid_aes128_gcm))) *cipher=HPKCS7_CONTENT_CIPHER_AES128_GCM;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes192_gcm,sizeof(hpkcs7_env_oid_aes192_gcm))) *cipher=HPKCS7_CONTENT_CIPHER_AES192_GCM;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes256_gcm,sizeof(hpkcs7_env_oid_aes256_gcm))) *cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes128_ccm,sizeof(hpkcs7_env_oid_aes128_ccm))) *cipher=HPKCS7_CONTENT_CIPHER_AES128_CCM;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes192_ccm,sizeof(hpkcs7_env_oid_aes192_ccm))) *cipher=HPKCS7_CONTENT_CIPHER_AES192_CCM;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes256_ccm,sizeof(hpkcs7_env_oid_aes256_ccm))) *cipher=HPKCS7_CONTENT_CIPHER_AES256_CCM;
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_chacha20_poly1305,sizeof(hpkcs7_env_oid_chacha20_poly1305))) *cipher=HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305;
    else return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_resolve_content_cipher(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_content_cipher_params_t *params)
{
    if((algorithm==NULL) || (params==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    memset(params,0,sizeof(*params));
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(algorithm->has_parameters)
    {
        if((algorithm->parameters==NULL) || (algorithm->parameters_length==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if((algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_content_cipher_t cipher=HPKCS7_CONTENT_CIPHER_DEFAULT;
    status=hpkcs7_env_decode_cipher_oid(algorithm,&cipher);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    params->cipher=cipher;
    params->key_length=hpkcs7_internal_content_cipher_key_length(cipher);
    params->aead=hpkcs7_internal_content_cipher_is_aead(cipher);
    switch(cipher)
    {
    case HPKCS7_CONTENT_CIPHER_AES128_CBC:
    case HPKCS7_CONTENT_CIPHER_AES192_CBC:
    case HPKCS7_CONTENT_CIPHER_AES256_CBC:
    {
        if(!algorithm->has_parameters)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_tlv_t params_tlv;
        status=hpkcs7_env_read_single_der(algorithm->parameters,algorithm->parameters_length,&effective,&params_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&params_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(params_tlv.value_length!=16U)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(params_tlv.value_length>effective.max_iv_length || params_tlv.value_length>sizeof(params->iv))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        memcpy(params->iv,params_tlv.value,params_tlv.value_length);
        params->iv_length=params_tlv.value_length;
        params->tag_length=0U;
    }
    break;
    case HPKCS7_CONTENT_CIPHER_AES128_GCM:
    case HPKCS7_CONTENT_CIPHER_AES192_GCM:
    case HPKCS7_CONTENT_CIPHER_AES256_GCM:
    case HPKCS7_CONTENT_CIPHER_AES128_CCM:
    case HPKCS7_CONTENT_CIPHER_AES192_CCM:
    case HPKCS7_CONTENT_CIPHER_AES256_CCM:
    {
        if(!algorithm->has_parameters)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_tlv_t params_tlv;
        status=hpkcs7_env_read_single_der(algorithm->parameters,algorithm->parameters_length,&effective,&params_tlv);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        bool ccm=(cipher==HPKCS7_CONTENT_CIPHER_AES128_CCM)||(cipher==HPKCS7_CONTENT_CIPHER_AES192_CCM)||(cipher==HPKCS7_CONTENT_CIPHER_AES256_CCM);
        status=hpkcs7_env_parse_gcm_ccm_parameters(&params_tlv,ccm,&effective,params);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    break;
    case HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305:
    {
        if(!algorithm->has_parameters)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_tlv_t params_tlv;
        status=hpkcs7_env_read_single_der(algorithm->parameters,algorithm->parameters_length,&effective,&params_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&params_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(params_tlv.value_length!=12U)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(params_tlv.value_length>effective.max_iv_length || params_tlv.value_length>sizeof(params->iv))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        memcpy(params->iv,params_tlv.value,params_tlv.value_length);
        params->iv_length=params_tlv.value_length;
        params->tag_length=16U;
    }
    break;
    default:
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return HPKCS7_OK;
}

static const uint8_t *hpkcs7_env_content_cipher_oid(hpkcs7_content_cipher_t cipher,size_t *oid_length)
{
    if(cipher==HPKCS7_CONTENT_CIPHER_DEFAULT)
    {
        cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
    }
    switch(cipher)
    {
    case HPKCS7_CONTENT_CIPHER_AES128_CBC: *oid_length=sizeof(hpkcs7_env_oid_aes128_cbc); return hpkcs7_env_oid_aes128_cbc;
    case HPKCS7_CONTENT_CIPHER_AES192_CBC: *oid_length=sizeof(hpkcs7_env_oid_aes192_cbc); return hpkcs7_env_oid_aes192_cbc;
    case HPKCS7_CONTENT_CIPHER_AES256_CBC: *oid_length=sizeof(hpkcs7_env_oid_aes256_cbc); return hpkcs7_env_oid_aes256_cbc;
    case HPKCS7_CONTENT_CIPHER_AES128_GCM: *oid_length=sizeof(hpkcs7_env_oid_aes128_gcm); return hpkcs7_env_oid_aes128_gcm;
    case HPKCS7_CONTENT_CIPHER_AES192_GCM: *oid_length=sizeof(hpkcs7_env_oid_aes192_gcm); return hpkcs7_env_oid_aes192_gcm;
    case HPKCS7_CONTENT_CIPHER_AES256_GCM: *oid_length=sizeof(hpkcs7_env_oid_aes256_gcm); return hpkcs7_env_oid_aes256_gcm;
    case HPKCS7_CONTENT_CIPHER_AES128_CCM: *oid_length=sizeof(hpkcs7_env_oid_aes128_ccm); return hpkcs7_env_oid_aes128_ccm;
    case HPKCS7_CONTENT_CIPHER_AES192_CCM: *oid_length=sizeof(hpkcs7_env_oid_aes192_ccm); return hpkcs7_env_oid_aes192_ccm;
    case HPKCS7_CONTENT_CIPHER_AES256_CCM: *oid_length=sizeof(hpkcs7_env_oid_aes256_ccm); return hpkcs7_env_oid_aes256_ccm;
    case HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305: *oid_length=sizeof(hpkcs7_env_oid_chacha20_poly1305); return hpkcs7_env_oid_chacha20_poly1305;
    default: *oid_length=0; return NULL;
    }
}

static hpkcs7_status_t hpkcs7_internal_build_content_cipher_algorithm(hpkcs7_content_cipher_t cipher,const uint8_t *iv,size_t iv_length,uint8_t tag_length,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if((iv==NULL) || (algorithm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t oid_length=0;
    const uint8_t *oid=hpkcs7_env_content_cipher_oid(cipher,&oid_length);
    if((oid==NULL) || (oid_length==0))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(cipher==HPKCS7_CONTENT_CIPHER_DEFAULT)
    {
        cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
    }
    if((iv_length==0) || (iv_length>effective.max_iv_length) || (iv_length>HPKCS7_MAX_IV_LENGTH))
    {
        return (iv_length>effective.max_iv_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_buffer_t params;
    hpkcs7_buffer_init(&params);
    hpkcs7_status_t status=HPKCS7_OK;
    bool aead=hpkcs7_internal_content_cipher_is_aead(cipher);
    if(!aead)
    {
        if(iv_length!=16U)
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&params,0x04,iv,iv_length);
        }
    }
    else if(cipher==HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305)
    {
        if((iv_length!=12U) || (tag_length!=0U && tag_length!=16U))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&params,0x04,iv,iv_length);
        }
    }
    else
    {
        bool ccm=(cipher==HPKCS7_CONTENT_CIPHER_AES128_CCM)||(cipher==HPKCS7_CONTENT_CIPHER_AES192_CCM)||(cipher==HPKCS7_CONTENT_CIPHER_AES256_CCM);
        size_t effective_tag=(tag_length==0U)?(ccm?12U:16U):(size_t)tag_length;
        if(ccm)
        {
            if((iv_length<7U) || (iv_length>13U))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            else if((effective_tag<4U) || (effective_tag>16U) || ((effective_tag%2U)!=0))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        else
        {
            if(iv_length!=12U)
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            else if((effective_tag<12U) || (effective_tag>16U))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        hpkcs7_buffer_t content;
        hpkcs7_buffer_init(&content);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&content,0x04,iv,iv_length);
        }
        if((status==HPKCS7_OK) && (effective_tag!=12U))
        {
            status=hpkcs7_buffer_append_integer(&content,(uint32_t)effective_tag);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&params,0x30,content.data,content.length);
        }
        hpkcs7_buffer_free(&content);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_set(algorithm,oid,oid_length,params.data,params.length,&effective);
    }
    hpkcs7_buffer_free(&params);
    return status;
}

/* 接收者标识与Originator标识 */

void hpkcs7_recipient_identifier_init(hpkcs7_recipient_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    memset(identifier,0,sizeof(*identifier));
}

void hpkcs7_recipient_identifier_free(hpkcs7_recipient_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&identifier->issuer,&identifier->issuer_length);
    hpkcs7_free_buffer(&identifier->serial_number,&identifier->serial_number_length);
    hpkcs7_free_buffer(&identifier->subject_key_identifier,&identifier->subject_key_identifier_length);
    hpkcs7_free_buffer(&identifier->date,&identifier->date_length);
    hpkcs7_free_buffer(&identifier->other,&identifier->other_length);
    memset(identifier,0,sizeof(*identifier));
}

void hpkcs7_originator_identifier_init(hpkcs7_originator_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    memset(identifier,0,sizeof(*identifier));
}

void hpkcs7_originator_identifier_free(hpkcs7_originator_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&identifier->issuer,&identifier->issuer_length);
    hpkcs7_free_buffer(&identifier->serial_number,&identifier->serial_number_length);
    hpkcs7_free_buffer(&identifier->subject_key_identifier,&identifier->subject_key_identifier_length);
    hpkcs7_free_buffer(&identifier->originator_key,&identifier->originator_key_length);
    memset(identifier,0,sizeof(*identifier));
}

void hpkcs7_kek_identifier_init(hpkcs7_kek_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    memset(identifier,0,sizeof(*identifier));
}

void hpkcs7_kek_identifier_free(hpkcs7_kek_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&identifier->key_identifier,&identifier->key_identifier_length);
    hpkcs7_free_buffer(&identifier->date,&identifier->date_length);
    hpkcs7_free_buffer(&identifier->other,&identifier->other_length);
    memset(identifier,0,sizeof(*identifier));
}

static hpkcs7_status_t hpkcs7_env_parse_issuer_and_serial(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,uint8_t **issuer,size_t *issuer_length,uint8_t **serial_number,size_t *serial_number_length)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (issuer==NULL) || (issuer_length==NULL)
            || (serial_number==NULL) || (serial_number_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *issuer=NULL;
    *issuer_length=0;
    *serial_number=NULL;
    *serial_number_length=0;
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t issuer_tlv;
    hpkcs7_status_t status=hpkcs7_read_sequence(&cursor,&issuer_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(issuer_tlv.length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_validate_der_children(state,&issuer_tlv,2);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_tlv_t serial_tlv;
    status=hpkcs7_read_integer_tlv(&cursor,&serial_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_env_validate_integer_nonnegative(&serial_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_alloc_copy(issuer_tlv.raw,issuer_tlv.length,issuer);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    *issuer_length=issuer_tlv.length;
    status=hpkcs7_alloc_copy(serial_tlv.raw,serial_tlv.length,serial_number);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_free_buffer(issuer,issuer_length);
        return status;
    }
    *serial_number_length=serial_tlv.length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parse_other_key_attribute(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,uint8_t **other,size_t *other_length)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (other==NULL) || (other_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *other=NULL;
    *other_length=0;
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
    hpkcs7_tlv_t oid_tlv;
    hpkcs7_status_t status=hpkcs7_read_oid(&cursor,state,&oid_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t attribute_tlv;
        status=hpkcs7_cursor_next(&cursor,&attribute_tlv);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        status=hpkcs7_validate_der_children(state,&attribute_tlv,2);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_TRAILING_DATA;
        }
    }
    if(tlv->length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_alloc_copy(tlv->raw,tlv->length,other);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    *other_length=tlv->length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parse_date_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,uint8_t **date,size_t *date_length)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (date==NULL) || (date_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *date=NULL;
    *date_length=0;
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_GENERALIZEDTIME,false)
            || !hpkcs7_internal_time_tlv_valid(tlv))
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(tlv->length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_status_t status=hpkcs7_alloc_copy(tlv->raw,tlv->length,date);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    *date_length=tlv->length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parse_recipient_identifier_inner(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,bool key_agree,hpkcs7_recipient_identifier_t *identifier)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        hpkcs7_status_t status=hpkcs7_env_parse_issuer_and_serial(state,tlv,limits,&identifier->issuer,&identifier->issuer_length,&identifier->serial_number,&identifier->serial_number_length);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_identifier_free(identifier);
            return status;
        }
        identifier->type=HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL;
        return HPKCS7_OK;
    }
    if(key_agree)
    {
        if(!hpkcs7_tlv_is_context(tlv,0,true))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        hpkcs7_cursor_t cursor;
        hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t ski_tlv;
        hpkcs7_status_t status=hpkcs7_cursor_next(&cursor,&ski_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&ski_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if((ski_tlv.value_length==0) || (ski_tlv.value_length>limits->max_content_length))
        {
            return (ski_tlv.value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
        }
        status=hpkcs7_alloc_copy(ski_tlv.value,ski_tlv.value_length,&identifier->subject_key_identifier);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_identifier_free(identifier);
            return status;
        }
        identifier->subject_key_identifier_length=ski_tlv.value_length;
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_tlv_t extra_tlv;
            status=hpkcs7_cursor_next(&cursor,&extra_tlv);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_recipient_identifier_free(identifier);
                return status;
            }
            if(hpkcs7_tlv_is_universal(&extra_tlv,HASN1_BER_TYPE_TAG_GENERALIZEDTIME,false))
            {
                status=hpkcs7_env_parse_date_tlv(state,&extra_tlv,limits,&identifier->date,&identifier->date_length);
                if(status!=HPKCS7_OK)
                {
                    hpkcs7_recipient_identifier_free(identifier);
                    return status;
                }
                identifier->has_date=true;
                if(hpkcs7_cursor_has_more(&cursor))
                {
                    hpkcs7_tlv_t other_tlv;
                    status=hpkcs7_cursor_next(&cursor,&other_tlv);
                    if(status!=HPKCS7_OK)
                    {
                        hpkcs7_recipient_identifier_free(identifier);
                        return status;
                    }
                    status=hpkcs7_env_parse_other_key_attribute(state,&other_tlv,limits,&identifier->other,&identifier->other_length);
                    if(status!=HPKCS7_OK)
                    {
                        hpkcs7_recipient_identifier_free(identifier);
                        return status;
                    }
                    identifier->has_other=true;
                }
            }
            else
            {
                status=hpkcs7_env_parse_other_key_attribute(state,&extra_tlv,limits,&identifier->other,&identifier->other_length);
                if(status!=HPKCS7_OK)
                {
                    hpkcs7_recipient_identifier_free(identifier);
                    return status;
                }
                identifier->has_other=true;
            }
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_recipient_identifier_free(identifier);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        identifier->type=HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,0,false))
    {
        if((tlv->value_length==0) || (tlv->value_length>limits->max_content_length))
        {
            return (tlv->value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
        }
        hpkcs7_status_t status=hpkcs7_alloc_copy(tlv->value,tlv->value_length,&identifier->subject_key_identifier);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        identifier->subject_key_identifier_length=tlv->value_length;
        identifier->type=HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        return HPKCS7_OK;
    }
    return HPKCS7_ERROR_UNEXPECTED_TAG;
}

hpkcs7_status_t hpkcs7_recipient_identifier_parse_ex(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,bool key_agree,hpkcs7_recipient_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_recipient_identifier_init(identifier);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_env_parse_recipient_identifier_inner(&state,&root,&effective,key_agree,identifier);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_identifier_free(identifier);
    }
    return status;
}

hpkcs7_status_t hpkcs7_recipient_identifier_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_recipient_identifier_t *identifier)
{
    return hpkcs7_recipient_identifier_parse_ex(der,der_length,limits,false,identifier);
}

static hpkcs7_status_t hpkcs7_env_encode_issuer_and_serial(hpkcs7_buffer_t *output,const uint8_t *issuer,size_t issuer_length,const uint8_t *serial_number,size_t serial_number_length,const hpkcs7_limits_t *limits)
{
    if((output==NULL) || (issuer==NULL) || (issuer_length==0) || (serial_number==NULL) || (serial_number_length==0))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if((issuer_length>limits->max_input_length) || (serial_number_length>limits->max_input_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    hpkcs7_tlv_t issuer_tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,issuer,issuer_length,0,&issuer_tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=issuer_length) || !hpkcs7_tlv_is_universal(&issuer_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_tlv_t serial_tlv;
    status=hpkcs7_validate_der_prefix(&state,serial_number,serial_number_length,0,&serial_tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=serial_number_length) || !hpkcs7_tlv_is_universal(&serial_tlv,HASN1_BER_TYPE_TAG_INTEGER,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    status=hpkcs7_env_validate_integer_nonnegative(&serial_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    status=hpkcs7_buffer_append(&content,issuer,issuer_length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(&content,serial_number,serial_number_length);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_env_encode_other_key_attribute(hpkcs7_buffer_t *output,const uint8_t *other,size_t other_length,const hpkcs7_limits_t *limits)
{
    if((output==NULL) || (other==NULL) || (other_length==0))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(other_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    hpkcs7_tlv_t other_tlv;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,other,other_length,0,&other_tlv,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=other_length) || !hpkcs7_tlv_is_universal(&other_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,other_tlv.value,other_tlv.value_length,1);
    hpkcs7_tlv_t oid_tlv;
    status=hpkcs7_read_oid(&cursor,&state,&oid_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t attribute_tlv;
        status=hpkcs7_cursor_next(&cursor,&attribute_tlv);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_TRAILING_DATA;
        }
    }
    return hpkcs7_buffer_append(output,other,other_length);
}

static hpkcs7_status_t hpkcs7_env_encode_recipient_identifier_inner(hpkcs7_buffer_t *output,const hpkcs7_recipient_identifier_t *identifier,bool key_agree,const hpkcs7_limits_t *limits)
{
    if((output==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(identifier->type==HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL)
    {
        if((identifier->subject_key_identifier!=NULL) || identifier->has_date || identifier->has_other)
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        return hpkcs7_env_encode_issuer_and_serial(output,identifier->issuer,identifier->issuer_length,identifier->serial_number,identifier->serial_number_length,limits);
    }
    if(identifier->type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
    {
        if((identifier->issuer!=NULL) || (identifier->serial_number!=NULL))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if((identifier->subject_key_identifier==NULL) || (identifier->subject_key_identifier_length==0))
        {
            return HPKCS7_ERROR_MISSING;
        }
        if(identifier->subject_key_identifier_length>limits->max_content_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        if(!key_agree)
        {
            if(identifier->has_date || identifier->has_other || (identifier->date!=NULL) || (identifier->other!=NULL))
            {
                return HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            return hpkcs7_buffer_append_tlv(output,0x80,identifier->subject_key_identifier,identifier->subject_key_identifier_length);
        }
        hpkcs7_buffer_t content;
        hpkcs7_buffer_init(&content);
        hpkcs7_status_t status=hpkcs7_buffer_append_tlv(&content,0x04,identifier->subject_key_identifier,identifier->subject_key_identifier_length);
        if((status==HPKCS7_OK) && identifier->has_date)
        {
            if((identifier->date==NULL) || (identifier->date_length==0))
            {
                status=HPKCS7_ERROR_MISSING;
            }
            else if(identifier->date_length>limits->max_content_length)
            {
                status=HPKCS7_ERROR_TOO_LARGE;
            }
            else
            {
                hpkcs7_tlv_t date_tlv;
                status=hpkcs7_env_read_single_der(identifier->date,identifier->date_length,limits,&date_tlv);
                if((status==HPKCS7_OK) && (!hpkcs7_tlv_is_universal(&date_tlv,HASN1_BER_TYPE_TAG_GENERALIZEDTIME,false)
                        || !hpkcs7_internal_time_tlv_valid(&date_tlv)))
                {
                    status=HPKCS7_ERROR_INVALID_ARGUMENT;
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append(&content,identifier->date,identifier->date_length);
                }
            }
        }
        else if(!identifier->has_date && ((identifier->date!=NULL) || (identifier->date_length!=0)))
        {
            status=HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if((status==HPKCS7_OK) && identifier->has_other)
        {
            status=hpkcs7_env_encode_other_key_attribute(&content,identifier->other,identifier->other_length,limits);
        }
        else if(!identifier->has_other && ((identifier->other!=NULL) || (identifier->other_length!=0)))
        {
            status=HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(output,0xA0,content.data,content.length);
        }
        hpkcs7_buffer_free(&content);
        return status;
    }
    return HPKCS7_ERROR_UNSUPPORTED;
}

hpkcs7_status_t hpkcs7_recipient_identifier_encode_ex(const hpkcs7_recipient_identifier_t *identifier,bool key_agree,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((identifier==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_buffer_t encoded;
    hpkcs7_buffer_init(&encoded);
    hpkcs7_status_t status=hpkcs7_env_encode_recipient_identifier_inner(&encoded,identifier,key_agree,&effective);
    if(status==HPKCS7_OK)
    {
        *output_length=encoded.length;
        if(output==NULL)
        {
            hpkcs7_buffer_free(&encoded);
            return HPKCS7_OK;
        }
        if(output_capacity<encoded.length)
        {
            hpkcs7_buffer_free(&encoded);
            return HPKCS7_ERROR_BUFFER_TOO_SMALL;
        }
        memcpy(output,encoded.data,encoded.length);
    }
    hpkcs7_buffer_free(&encoded);
    return status;
}

hpkcs7_status_t hpkcs7_recipient_identifier_encode(const hpkcs7_recipient_identifier_t *identifier,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    return hpkcs7_recipient_identifier_encode_ex(identifier,false,output,output_capacity,output_length,limits);
}

static hpkcs7_status_t hpkcs7_env_parse_originator_inner(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,hpkcs7_originator_identifier_t *identifier)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        hpkcs7_status_t status=hpkcs7_env_parse_issuer_and_serial(state,tlv,limits,&identifier->issuer,&identifier->issuer_length,&identifier->serial_number,&identifier->serial_number_length);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_originator_identifier_free(identifier);
            return status;
        }
        identifier->type=HPKCS7_ORIGINATOR_IDENTIFIER_ISSUER_AND_SERIAL;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,0,false))
    {
        if((tlv->value_length==0) || (tlv->value_length>limits->max_content_length))
        {
            return (tlv->value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
        }
        hpkcs7_status_t status=hpkcs7_alloc_copy(tlv->value,tlv->value_length,&identifier->subject_key_identifier);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        identifier->subject_key_identifier_length=tlv->value_length;
        identifier->type=HPKCS7_ORIGINATOR_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        return HPKCS7_OK;
    }
    if(hpkcs7_tlv_is_context(tlv,1,true))
    {
        if((tlv->value_length==0) || (tlv->value_length>limits->max_content_length))
        {
            return (tlv->value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
        }
        size_t header_size=hpkcs7_der_header_size(tlv->value_length);
        size_t total=0;
        if(!hpkcs7_size_add(header_size,tlv->value_length,&total) || (total>limits->max_input_length))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        uint8_t *spki=(uint8_t *)hmalloc(total);
        if(spki==NULL)
        {
            return HPKCS7_ERROR_ALLOCATION;
        }
        size_t offset=hpkcs7_der_write_header(0x30,tlv->value_length,spki);
        memcpy(spki+offset,tlv->value,tlv->value_length);
        hpkcs7_parse_state_t spki_state;
        hpkcs7_state_init(&spki_state,limits);
        hpkcs7_tlv_t spki_tlv;
        size_t consumed=0;
        hpkcs7_status_t status=hpkcs7_validate_der_prefix(&spki_state,spki,total,0,&spki_tlv,&consumed);
        if(status==HPKCS7_OK)
        {
            if(consumed!=total)
            {
                status=HPKCS7_ERROR_TRAILING_DATA;
            }
            else
            {
                hpkcs7_cursor_t cursor;
                hpkcs7_cursor_init(&cursor,&spki_state,spki_tlv.value,spki_tlv.value_length,1);
                hpkcs7_tlv_t algorithm_tlv;
                hpkcs7_tlv_t key_tlv;
                status=hpkcs7_cursor_next(&cursor,&algorithm_tlv);
                if(status==HPKCS7_OK)
                {
                    if(!hpkcs7_tlv_is_universal(&algorithm_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
                    {
                        status=HPKCS7_ERROR_UNEXPECTED_TAG;
                    }
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_cursor_next(&cursor,&key_tlv);
                }
                if((status==HPKCS7_OK) && !hpkcs7_tlv_is_universal(&key_tlv,HASN1_BER_TYPE_TAG_BITSTRING,false))
                {
                    status=HPKCS7_ERROR_UNEXPECTED_TAG;
                }
                if((status==HPKCS7_OK) && hpkcs7_cursor_has_more(&cursor))
                {
                    status=HPKCS7_ERROR_TRAILING_DATA;
                }
                if((status==HPKCS7_OK) && ((key_tlv.value_length==0) || (key_tlv.value[0]!=0x00)))
                {
                    status=HPKCS7_ERROR_MALFORMED;
                }
            }
        }
        if(status==HPKCS7_OK)
        {
            identifier->originator_key=spki;
            identifier->originator_key_length=total;
            identifier->type=HPKCS7_ORIGINATOR_IDENTIFIER_KEY;
            return HPKCS7_OK;
        }
        hsecure_zero(spki,total);
        hfree(spki);
        return status;
    }
    return HPKCS7_ERROR_UNEXPECTED_TAG;
}

hpkcs7_status_t hpkcs7_originator_identifier_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_originator_identifier_t *identifier)
{
    if(identifier==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_originator_identifier_init(identifier);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_env_parse_originator_inner(&state,&root,&effective,identifier);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_originator_identifier_free(identifier);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_env_encode_originator_inner(hpkcs7_buffer_t *output,const hpkcs7_originator_identifier_t *identifier,const hpkcs7_limits_t *limits)
{
    if((output==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(identifier->type==HPKCS7_ORIGINATOR_IDENTIFIER_ISSUER_AND_SERIAL)
    {
        if((identifier->subject_key_identifier!=NULL) || (identifier->originator_key!=NULL))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        return hpkcs7_env_encode_issuer_and_serial(output,identifier->issuer,identifier->issuer_length,identifier->serial_number,identifier->serial_number_length,limits);
    }
    if(identifier->type==HPKCS7_ORIGINATOR_IDENTIFIER_SUBJECT_KEY_IDENTIFIER)
    {
        if((identifier->issuer!=NULL) || (identifier->serial_number!=NULL) || (identifier->originator_key!=NULL))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if((identifier->subject_key_identifier==NULL) || (identifier->subject_key_identifier_length==0))
        {
            return HPKCS7_ERROR_MISSING;
        }
        if(identifier->subject_key_identifier_length>limits->max_content_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        return hpkcs7_buffer_append_tlv(output,0x80,identifier->subject_key_identifier,identifier->subject_key_identifier_length);
    }
    if(identifier->type==HPKCS7_ORIGINATOR_IDENTIFIER_KEY)
    {
        if((identifier->issuer!=NULL) || (identifier->serial_number!=NULL) || (identifier->subject_key_identifier!=NULL))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if((identifier->originator_key==NULL) || (identifier->originator_key_length==0))
        {
            return HPKCS7_ERROR_MISSING;
        }
        if(identifier->originator_key_length>limits->max_content_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        hpkcs7_parse_state_t state;
        hpkcs7_state_init(&state,limits);
        hpkcs7_tlv_t spki_tlv;
        size_t consumed=0;
        hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,identifier->originator_key,identifier->originator_key_length,0,&spki_tlv,&consumed);
        if((status!=HPKCS7_OK) || (consumed!=identifier->originator_key_length)
                || !hpkcs7_tlv_is_universal(&spki_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        return hpkcs7_buffer_append_tlv(output,0xA1,spki_tlv.value,spki_tlv.value_length);
    }
    return HPKCS7_ERROR_UNSUPPORTED;
}

hpkcs7_status_t hpkcs7_originator_identifier_encode(const hpkcs7_originator_identifier_t *identifier,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((identifier==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_buffer_t encoded;
    hpkcs7_buffer_init(&encoded);
    hpkcs7_status_t status=hpkcs7_env_encode_originator_inner(&encoded,identifier,&effective);
    if(status==HPKCS7_OK)
    {
        *output_length=encoded.length;
        if(output==NULL)
        {
            hpkcs7_buffer_free(&encoded);
            return HPKCS7_OK;
        }
        if(output_capacity<encoded.length)
        {
            hpkcs7_buffer_free(&encoded);
            return HPKCS7_ERROR_BUFFER_TOO_SMALL;
        }
        memcpy(output,encoded.data,encoded.length);
    }
    hpkcs7_buffer_free(&encoded);
    return status;
}

/* 算法参数解析与构造 */

static void hpkcs7_internal_oaep_params_init(hpkcs7_oaep_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->hash=HX509_DIGEST_ALGORITHM_SHA1;
    params->mgf_hash=HX509_DIGEST_ALGORITHM_SHA1;
}

static void hpkcs7_internal_oaep_params_free(hpkcs7_oaep_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&params->label,&params->label_length);
    memset(params,0,sizeof(*params));
}

static bool hpkcs7_env_oaep_hash_supported(hx509_digest_algorithm_t digest)
{
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_SHA1:
    case HX509_DIGEST_ALGORITHM_SHA224:
    case HX509_DIGEST_ALGORITHM_SHA256:
    case HX509_DIGEST_ALGORITHM_SHA384:
    case HX509_DIGEST_ALGORITHM_SHA512:
        return true;
    default:
        return false;
    }
}

static hpkcs7_status_t hpkcs7_env_parse_explicit_algorithm(const hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *wrapper,uint64_t tag,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if(!hpkcs7_tlv_is_context(wrapper,tag,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_tlv_t inner;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_read_der_shallow((hpkcs7_parse_state_t *)state,wrapper->value,wrapper->value_length,2,&inner,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=wrapper->value_length))
    {
        return (status==HPKCS7_OK)?HPKCS7_ERROR_TRAILING_DATA:status;
    }
    if(!hpkcs7_tlv_is_universal(&inner,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    return hpkcs7_algorithm_identifier_parse(inner.raw,inner.length,algorithm,limits);
}

static hpkcs7_status_t hpkcs7_internal_parse_oaep_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_oaep_params_t *params)
{
    if((algorithm==NULL) || (params==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_internal_oaep_params_init(params);
    if(!hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_rsa_oaep,sizeof(hpkcs7_env_oid_rsa_oaep)))
    {
        hpkcs7_internal_oaep_params_free(params);
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(!algorithm->has_parameters || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
    {
        hpkcs7_internal_oaep_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_status_t status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_internal_oaep_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_tlv_t sequence;
    status=hpkcs7_env_read_single_der(algorithm->parameters,algorithm->parameters_length,&effective,&sequence);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&sequence,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        hpkcs7_internal_oaep_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,sequence.value,sequence.value_length,1);
    uint32_t last_tag=0;
    bool has_last=false;
    while(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t field;
        status=hpkcs7_cursor_next(&cursor,&field);
        if(status!=HPKCS7_OK)
        {
            break;
        }
        if((field.type.type&0xC0u)!=0x80u)
        {
            status=HPKCS7_ERROR_UNEXPECTED_TAG;
            break;
        }
        uint64_t tag=hasn1_ber_type_tag_get(&field.type);
        if((tag>2U) || (has_last && ((uint32_t)tag<=last_tag)) || !field.constructed)
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
            break;
        }
        last_tag=(uint32_t)tag;
        has_last=true;
        if(tag==0)
        {
            hpkcs7_algorithm_identifier_t hash_alg;
            hpkcs7_algorithm_identifier_init(&hash_alg);
            status=hpkcs7_env_parse_explicit_algorithm(&state,&field,tag,&effective,&hash_alg);
            if(status==HPKCS7_OK)
            {
                hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
                status=hpkcs7_internal_validate_digest_algorithm(&hash_alg,&effective,&digest);
                if((status==HPKCS7_OK) && !hpkcs7_env_oaep_hash_supported(digest))
                {
                    status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                }
                if(status==HPKCS7_OK)
                {
                    params->hash=digest;
                }
            }
            hpkcs7_algorithm_identifier_free(&hash_alg);
        }
        else if(tag==1)
        {
            hpkcs7_algorithm_identifier_t mgf_alg;
            hpkcs7_algorithm_identifier_init(&mgf_alg);
            status=hpkcs7_env_parse_explicit_algorithm(&state,&field,tag,&effective,&mgf_alg);
            if(status==HPKCS7_OK)
            {
                if(!hpkcs7_env_algorithm_oid(&mgf_alg,hpkcs7_env_oid_mgf1,sizeof(hpkcs7_env_oid_mgf1)))
                {
                    status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                }
            }
            if((status==HPKCS7_OK) && (!mgf_alg.has_parameters || (mgf_alg.parameters==NULL) || (mgf_alg.parameters_length==0)))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            if(status==HPKCS7_OK)
            {
                hpkcs7_algorithm_identifier_t inner_hash;
                hpkcs7_algorithm_identifier_init(&inner_hash);
                status=hpkcs7_algorithm_identifier_parse(mgf_alg.parameters,mgf_alg.parameters_length,&inner_hash,&effective);
                if(status==HPKCS7_OK)
                {
                    hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
                    status=hpkcs7_internal_validate_digest_algorithm(&inner_hash,&effective,&digest);
                    if((status==HPKCS7_OK) && !hpkcs7_env_oaep_hash_supported(digest))
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                    if(status==HPKCS7_OK)
                    {
                        params->mgf_hash=digest;
                    }
                }
                hpkcs7_algorithm_identifier_free(&inner_hash);
            }
            hpkcs7_algorithm_identifier_free(&mgf_alg);
        }
        else
        {
            hpkcs7_algorithm_identifier_t source_alg;
            hpkcs7_algorithm_identifier_init(&source_alg);
            status=hpkcs7_env_parse_explicit_algorithm(&state,&field,tag,&effective,&source_alg);
            if(status==HPKCS7_OK)
            {
                if(!hpkcs7_env_algorithm_oid(&source_alg,hpkcs7_env_oid_pspecified,sizeof(hpkcs7_env_oid_pspecified)))
                {
                    status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                }
            }
            if(status==HPKCS7_OK)
            {
                hpkcs7_tlv_t label_tlv;
                status=hpkcs7_env_read_single_der(source_alg.parameters,source_alg.parameters_length,&effective,&label_tlv);
                if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&label_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
                if((status==HPKCS7_OK) && (label_tlv.value_length>effective.max_content_length))
                {
                    status=HPKCS7_ERROR_TOO_LARGE;
                }
                if((status==HPKCS7_OK) && (label_tlv.value_length>0))
                {
                    status=hpkcs7_alloc_copy(label_tlv.value,label_tlv.value_length,&params->label);
                    if(status==HPKCS7_OK)
                    {
                        params->label_length=label_tlv.value_length;
                    }
                }
            }
            hpkcs7_algorithm_identifier_free(&source_alg);
        }
        if(status!=HPKCS7_OK)
        {
            break;
        }
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_internal_oaep_params_free(params);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_env_build_digest_algorithm(hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    size_t oid_length=0;
    const uint8_t *oid=hpkcs7_internal_digest_oid(digest,&oid_length);
    if((oid==NULL) || (oid_length==0))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return hpkcs7_algorithm_identifier_set(algorithm,oid,oid_length,NULL,0,limits);
}

static hpkcs7_status_t hpkcs7_internal_build_oaep_algorithm(hx509_digest_algorithm_t hash,hx509_digest_algorithm_t mgf_hash,const uint8_t *label,size_t label_length,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if((algorithm==NULL) || (label_length>0 && label==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(!hpkcs7_env_oaep_hash_supported(hash) || !hpkcs7_env_oaep_hash_supported(mgf_hash))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(label_length>effective.max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_buffer_t params_content;
    hpkcs7_buffer_init(&params_content);
    hpkcs7_status_t status=HPKCS7_OK;
    if(hash!=HX509_DIGEST_ALGORITHM_SHA1)
    {
        hpkcs7_algorithm_identifier_t hash_alg;
        hpkcs7_algorithm_identifier_init(&hash_alg);
        status=hpkcs7_env_build_digest_algorithm(hash,&effective,&hash_alg);
        size_t length=0;
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_algorithm_identifier_encode(&hash_alg,NULL,0,&length,&effective);
        }
        if(status==HPKCS7_OK)
        {
            uint8_t *der=(uint8_t *)hmalloc(length);
            if(der==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            else
            {
                size_t der_length=length;
                status=hpkcs7_algorithm_identifier_encode(&hash_alg,der,der_length,&der_length,&effective);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append_tlv(&params_content,0xA0,der,der_length);
                }
                hsecure_zero(der,length);
                hfree(der);
            }
        }
        hpkcs7_algorithm_identifier_free(&hash_alg);
    }
    if((status==HPKCS7_OK) && (mgf_hash!=HX509_DIGEST_ALGORITHM_SHA1))
    {
        hpkcs7_algorithm_identifier_t hash_alg;
        hpkcs7_algorithm_identifier_init(&hash_alg);
        status=hpkcs7_env_build_digest_algorithm(mgf_hash,&effective,&hash_alg);
        uint8_t *hash_der=NULL;
        size_t hash_der_length=0;
        if(status==HPKCS7_OK)
        {
            size_t length=0;
            status=hpkcs7_algorithm_identifier_encode(&hash_alg,NULL,0,&length,&effective);
            if(status==HPKCS7_OK)
            {
                hash_der=(uint8_t *)hmalloc(length);
                if(hash_der==NULL)
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    status=hpkcs7_algorithm_identifier_encode(&hash_alg,hash_der,length,&hash_der_length,&effective);
                }
            }
        }
        hpkcs7_algorithm_identifier_free(&hash_alg);
        if(status==HPKCS7_OK)
        {
            hpkcs7_algorithm_identifier_t mgf;
            hpkcs7_algorithm_identifier_init(&mgf);
            status=hpkcs7_algorithm_identifier_set(&mgf,hpkcs7_env_oid_mgf1,sizeof(hpkcs7_env_oid_mgf1),hash_der,hash_der_length,&effective);
            if(status==HPKCS7_OK)
            {
                size_t length=0;
                status=hpkcs7_algorithm_identifier_encode(&mgf,NULL,0,&length,&effective);
                uint8_t *der=NULL;
                if(status==HPKCS7_OK)
                {
                    der=(uint8_t *)hmalloc(length);
                    if(der==NULL)
                    {
                        status=HPKCS7_ERROR_ALLOCATION;
                    }
                    else
                    {
                        size_t der_length=length;
                        status=hpkcs7_algorithm_identifier_encode(&mgf,der,der_length,&der_length,&effective);
                        if(status==HPKCS7_OK)
                        {
                            status=hpkcs7_buffer_append_tlv(&params_content,0xA1,der,der_length);
                        }
                        hsecure_zero(der,length);
                        hfree(der);
                    }
                }
            }
            hpkcs7_algorithm_identifier_free(&mgf);
        }
        if(hash_der!=NULL)
        {
            hsecure_zero(hash_der,hash_der_length);
            hfree(hash_der);
        }
    }
    if((status==HPKCS7_OK) && (label_length>0))
    {
        hpkcs7_algorithm_identifier_t source;
        hpkcs7_algorithm_identifier_init(&source);
        hpkcs7_buffer_t label_encoding;
        hpkcs7_buffer_init(&label_encoding);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&label_encoding,0x04,label,label_length);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_algorithm_identifier_set(&source,hpkcs7_env_oid_pspecified,sizeof(hpkcs7_env_oid_pspecified),label_encoding.data,label_encoding.length,&effective);
        }
        hpkcs7_buffer_free(&label_encoding);
        if(status==HPKCS7_OK)
        {
            size_t length=0;
            status=hpkcs7_algorithm_identifier_encode(&source,NULL,0,&length,&effective);
            if(status==HPKCS7_OK)
            {
                uint8_t *der=(uint8_t *)hmalloc(length);
                if(der==NULL)
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    size_t der_length=length;
                    status=hpkcs7_algorithm_identifier_encode(&source,der,der_length,&der_length,&effective);
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_buffer_append_tlv(&params_content,0xA2,der,der_length);
                    }
                    hsecure_zero(der,length);
                    hfree(der);
                }
            }
        }
        hpkcs7_algorithm_identifier_free(&source);
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t parameters;
        hpkcs7_buffer_init(&parameters);
        status=hpkcs7_buffer_append_tlv(&parameters,0x30,params_content.data,params_content.length);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_algorithm_identifier_set(algorithm,hpkcs7_env_oid_rsa_oaep,sizeof(hpkcs7_env_oid_rsa_oaep),parameters.data,parameters.length,&effective);
        }
        hpkcs7_buffer_free(&parameters);
    }
    hpkcs7_buffer_free(&params_content);
    return status;
}

static hpkcs7_status_t hpkcs7_internal_resolve_key_wrap_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_key_wrap_info_t *info)
{
    if((algorithm==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    memset(info,0,sizeof(*info));
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(algorithm->has_parameters)
    {
        if((algorithm->parameters==NULL) || (algorithm->parameters_length==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if((algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes128_wrap,sizeof(hpkcs7_env_oid_aes128_wrap)))
    {
        info->algorithm=HPKCS7_KEY_WRAP_AES128; info->key_length=16; return hpkcs7_env_parameters_absent(algorithm);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes192_wrap,sizeof(hpkcs7_env_oid_aes192_wrap)))
    {
        info->algorithm=HPKCS7_KEY_WRAP_AES192; info->key_length=24; return hpkcs7_env_parameters_absent(algorithm);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes256_wrap,sizeof(hpkcs7_env_oid_aes256_wrap)))
    {
        info->algorithm=HPKCS7_KEY_WRAP_AES256; info->key_length=32; return hpkcs7_env_parameters_absent(algorithm);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes128_wrap_pad,sizeof(hpkcs7_env_oid_aes128_wrap_pad)))
    {
        info->algorithm=HPKCS7_KEY_WRAP_AES128_PAD; info->key_length=16; return hpkcs7_env_parameters_absent(algorithm);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes192_wrap_pad,sizeof(hpkcs7_env_oid_aes192_wrap_pad)))
    {
        info->algorithm=HPKCS7_KEY_WRAP_AES192_PAD; info->key_length=24; return hpkcs7_env_parameters_absent(algorithm);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_aes256_wrap_pad,sizeof(hpkcs7_env_oid_aes256_wrap_pad)))
    {
        info->algorithm=HPKCS7_KEY_WRAP_AES256_PAD; info->key_length=32; return hpkcs7_env_parameters_absent(algorithm);
    }
    return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
}

static hpkcs7_status_t hpkcs7_internal_build_key_wrap_algorithm(hpkcs7_key_wrap_algorithm_t wrap,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if(algorithm==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    switch(wrap)
    {
    case HPKCS7_KEY_WRAP_AES128: oid=hpkcs7_env_oid_aes128_wrap; oid_length=sizeof(hpkcs7_env_oid_aes128_wrap); break;
    case HPKCS7_KEY_WRAP_AES192: oid=hpkcs7_env_oid_aes192_wrap; oid_length=sizeof(hpkcs7_env_oid_aes192_wrap); break;
    case HPKCS7_KEY_WRAP_AES256: oid=hpkcs7_env_oid_aes256_wrap; oid_length=sizeof(hpkcs7_env_oid_aes256_wrap); break;
    case HPKCS7_KEY_WRAP_AES128_PAD: oid=hpkcs7_env_oid_aes128_wrap_pad; oid_length=sizeof(hpkcs7_env_oid_aes128_wrap_pad); break;
    case HPKCS7_KEY_WRAP_AES192_PAD: oid=hpkcs7_env_oid_aes192_wrap_pad; oid_length=sizeof(hpkcs7_env_oid_aes192_wrap_pad); break;
    case HPKCS7_KEY_WRAP_AES256_PAD: oid=hpkcs7_env_oid_aes256_wrap_pad; oid_length=sizeof(hpkcs7_env_oid_aes256_wrap_pad); break;
    default: return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    return hpkcs7_algorithm_identifier_set(algorithm,oid,oid_length,NULL,0,limits);
}

static hpkcs7_status_t hpkcs7_env_algorithm_to_der(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,uint8_t **output,size_t *output_length)
{
    if((algorithm==NULL) || (output==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    *output=NULL;
    *output_length=0;
    size_t length=0;
    hpkcs7_status_t status=hpkcs7_algorithm_identifier_encode(algorithm,NULL,0,&length,limits);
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
    status=hpkcs7_algorithm_identifier_encode(algorithm,der,length,&encoded_length,limits);
    if(status!=HPKCS7_OK)
    {
        hsecure_zero(der,length);
        hfree(der);
        return status;
    }
    *output=der;
    *output_length=encoded_length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_resolve_hpke_kem_parameters(const hpkcs7_algorithm_identifier_t *algorithm,bool hpke,const hpkcs7_limits_t *limits,hpkcs7_key_agreement_scheme_t *scheme)
{
    if(!algorithm->has_parameters || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_tlv_t sequence;
    hpkcs7_status_t status=hpkcs7_env_read_single_der(algorithm->parameters,algorithm->parameters_length,limits,&sequence);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&sequence,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,sequence.value,sequence.value_length,1);
    hpkcs7_tlv_t wrap_tlv;
    status=hpkcs7_cursor_next(&cursor,&wrap_tlv);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&wrap_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_algorithm_identifier_t wrap_alg;
    hpkcs7_algorithm_identifier_init(&wrap_alg);
    status=hpkcs7_algorithm_identifier_parse(wrap_tlv.raw,wrap_tlv.length,&wrap_alg,limits);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&wrap_alg,limits,&scheme->wrap);
    }
    hpkcs7_algorithm_identifier_free(&wrap_alg);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpke)
    {
        uint32_t values[3]={0,0,0};
        for(size_t i=0; i<3; i++)
        {
            hpkcs7_tlv_t integer_tlv;
            status=hpkcs7_read_integer_tlv(&cursor,&integer_tlv);
            if(status!=HPKCS7_OK)
            {
                return HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            status=hpkcs7_integer_tlv_to_u32(&integer_tlv,&values[i]);
            if((status!=HPKCS7_OK) || (values[i]>0xFFFFU))
            {
                return HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        scheme->is_hpke=true;
        scheme->hpke_kem_id=(uint16_t)values[0];
        scheme->hpke_kdf_id=(uint16_t)values[1];
        scheme->hpke_aead_id=(uint16_t)values[2];
        switch(scheme->hpke_kdf_id)
        {
        case 0x0001: scheme->hash=HX509_DIGEST_ALGORITHM_SHA256; break;
        case 0x0002: scheme->hash=HX509_DIGEST_ALGORITHM_SHA384; break;
        case 0x0003: scheme->hash=HX509_DIGEST_ALGORITHM_SHA512; break;
        default: return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if((scheme->hpke_aead_id!=0x0001U) && (scheme->hpke_aead_id!=0x0002U) && (scheme->hpke_aead_id!=0x0003U))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        return HPKCS7_OK;
    }
    hpkcs7_tlv_t hash_tlv;
    status=hpkcs7_cursor_next(&cursor,&hash_tlv);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&hash_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true) || hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_algorithm_identifier_t hash_alg;
    hpkcs7_algorithm_identifier_init(&hash_alg);
    status=hpkcs7_algorithm_identifier_parse(hash_tlv.raw,hash_tlv.length,&hash_alg,limits);
    if((status==HPKCS7_OK) && (hpkcs7_env_parameters_absent_or_null(&hash_alg)!=HPKCS7_OK))
    {
        status=HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_validate_digest_algorithm(&hash_alg,limits,&scheme->hash);
    }
    hpkcs7_algorithm_identifier_free(&hash_alg);
    if((status==HPKCS7_OK) && (scheme->hash!=HX509_DIGEST_ALGORITHM_SHA1)
            && (scheme->hash!=HX509_DIGEST_ALGORITHM_SHA224) && (scheme->hash!=HX509_DIGEST_ALGORITHM_SHA256)
            && (scheme->hash!=HX509_DIGEST_ALGORITHM_SHA384) && (scheme->hash!=HX509_DIGEST_ALGORITHM_SHA512))
    {
        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(status==HPKCS7_OK)
    {
        scheme->is_kem=true;
    }
    return status;
}

static hpkcs7_status_t hpkcs7_internal_resolve_key_agreement_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_key_agreement_scheme_t *scheme)
{
    if((algorithm==NULL) || (scheme==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    memset(scheme,0,sizeof(*scheme));
    hpkcs7_status_t status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(algorithm->has_parameters)
    {
        if((algorithm->parameters==NULL) || (algorithm->parameters_length==0))
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
        if(status!=HPKCS7_OK)
        {
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    else if((algorithm->parameters!=NULL) || (algorithm->parameters_length!=0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_hpke_agree,sizeof(hpkcs7_env_oid_hpke_agree)))
    {
        return hpkcs7_env_resolve_hpke_kem_parameters(algorithm,true,&effective,scheme);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_kem_agree,sizeof(hpkcs7_env_oid_kem_agree)))
    {
        return hpkcs7_env_resolve_hpke_kem_parameters(algorithm,false,&effective,scheme);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_sha1,sizeof(hpkcs7_env_oid_ecdh_sha1)))
    {
        scheme->is_ecdh=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA1;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_sha224,sizeof(hpkcs7_env_oid_ecdh_sha224)))
    {
        scheme->is_ecdh=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA224;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_sha256,sizeof(hpkcs7_env_oid_ecdh_sha256)))
    {
        scheme->is_ecdh=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA256;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_sha384,sizeof(hpkcs7_env_oid_ecdh_sha384)))
    {
        scheme->is_ecdh=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA384;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_sha512,sizeof(hpkcs7_env_oid_ecdh_sha512)))
    {
        scheme->is_ecdh=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA512;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_hkdf_sha256,sizeof(hpkcs7_env_oid_ecdh_hkdf_sha256)))
    {
        scheme->is_ecdh=true; scheme->is_hkdf=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA256;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_hkdf_sha384,sizeof(hpkcs7_env_oid_ecdh_hkdf_sha384)))
    {
        scheme->is_ecdh=true; scheme->is_hkdf=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA384;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_ecdh_hkdf_sha512,sizeof(hpkcs7_env_oid_ecdh_hkdf_sha512)))
    {
        scheme->is_ecdh=true; scheme->is_hkdf=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA512;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_dh_esdh,sizeof(hpkcs7_env_oid_dh_esdh)))
    {
        scheme->is_dh=true; scheme->hash=HX509_DIGEST_ALGORITHM_SHA1;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_gost_agree256,sizeof(hpkcs7_env_oid_gost_agree256)))
    {
        scheme->is_gost=true; scheme->gost_512=false;
    }
    else if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_gost_agree512,sizeof(hpkcs7_env_oid_gost_agree512)))
    {
        scheme->is_gost=true; scheme->gost_512=true;
    }
    else
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(!algorithm->has_parameters)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_algorithm_identifier_t wrap_algorithm;
    hpkcs7_algorithm_identifier_init(&wrap_algorithm);
    status=hpkcs7_algorithm_identifier_parse(algorithm->parameters,algorithm->parameters_length,&wrap_algorithm,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&wrap_algorithm,&effective,&scheme->wrap);
    }
    hpkcs7_algorithm_identifier_free(&wrap_algorithm);
    return status;
}

static hpkcs7_status_t hpkcs7_internal_build_key_agreement_algorithm(const hpkcs7_key_agreement_scheme_t *scheme,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if((scheme==NULL) || (algorithm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    if(scheme->is_hpke || scheme->is_kem)
    {
        oid=scheme->is_hpke?hpkcs7_env_oid_hpke_agree:hpkcs7_env_oid_kem_agree;
        oid_length=scheme->is_hpke?sizeof(hpkcs7_env_oid_hpke_agree):sizeof(hpkcs7_env_oid_kem_agree);
        hpkcs7_algorithm_identifier_t wrap_algorithm;
        hpkcs7_algorithm_identifier_init(&wrap_algorithm);
        hpkcs7_status_t status=hpkcs7_internal_build_key_wrap_algorithm(scheme->wrap.algorithm,&effective,&wrap_algorithm);
        uint8_t *wrap_der=NULL;
        size_t wrap_der_length=0;
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_algorithm_to_der(&wrap_algorithm,&effective,&wrap_der,&wrap_der_length);
        }
        hpkcs7_algorithm_identifier_free(&wrap_algorithm);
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
        if(scheme->is_hpke)
        {
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_integer(&content,scheme->hpke_kem_id);
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_integer(&content,scheme->hpke_kdf_id);
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_integer(&content,scheme->hpke_aead_id);
            }
        }
        else if(status==HPKCS7_OK)
        {
            size_t hash_oid_length=0;
            const uint8_t *hash_oid=hpkcs7_internal_digest_oid(scheme->hash,&hash_oid_length);
            if((hash_oid==NULL) || (hash_oid_length==0U))
            {
                status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
            }
            if(status==HPKCS7_OK)
            {
                hpkcs7_algorithm_identifier_t hash_alg;
                hpkcs7_algorithm_identifier_init(&hash_alg);
                status=hpkcs7_algorithm_identifier_set(&hash_alg,hash_oid,hash_oid_length,NULL,0U,&effective);
                uint8_t *hash_der=NULL;
                size_t hash_der_length=0;
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_env_algorithm_to_der(&hash_alg,&effective,&hash_der,&hash_der_length);
                }
                hpkcs7_algorithm_identifier_free(&hash_alg);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append(&content,hash_der,hash_der_length);
                }
                if(hash_der!=NULL)
                {
                    hsecure_zero(hash_der,hash_der_length);
                    hfree(hash_der);
                }
            }
        }
        hpkcs7_buffer_t parameters;
        hpkcs7_buffer_init(&parameters);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&parameters,0x30,content.data,content.length);
        }
        hpkcs7_buffer_free(&content);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_algorithm_identifier_set(algorithm,oid,oid_length,parameters.data,parameters.length,&effective);
        }
        hpkcs7_buffer_free(&parameters);
        return status;
    }
    if(scheme->is_ecdh)
    {
        if(scheme->is_hkdf)
        {
            switch(scheme->hash)
            {
            case HX509_DIGEST_ALGORITHM_SHA256: oid=hpkcs7_env_oid_ecdh_hkdf_sha256; oid_length=sizeof(hpkcs7_env_oid_ecdh_hkdf_sha256); break;
            case HX509_DIGEST_ALGORITHM_SHA384: oid=hpkcs7_env_oid_ecdh_hkdf_sha384; oid_length=sizeof(hpkcs7_env_oid_ecdh_hkdf_sha384); break;
            case HX509_DIGEST_ALGORITHM_SHA512: oid=hpkcs7_env_oid_ecdh_hkdf_sha512; oid_length=sizeof(hpkcs7_env_oid_ecdh_hkdf_sha512); break;
            default: return HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
        else
        {
            switch(scheme->hash)
            {
            case HX509_DIGEST_ALGORITHM_SHA1: oid=hpkcs7_env_oid_ecdh_sha1; oid_length=sizeof(hpkcs7_env_oid_ecdh_sha1); break;
            case HX509_DIGEST_ALGORITHM_SHA224: oid=hpkcs7_env_oid_ecdh_sha224; oid_length=sizeof(hpkcs7_env_oid_ecdh_sha224); break;
            case HX509_DIGEST_ALGORITHM_SHA256: oid=hpkcs7_env_oid_ecdh_sha256; oid_length=sizeof(hpkcs7_env_oid_ecdh_sha256); break;
            case HX509_DIGEST_ALGORITHM_SHA384: oid=hpkcs7_env_oid_ecdh_sha384; oid_length=sizeof(hpkcs7_env_oid_ecdh_sha384); break;
            case HX509_DIGEST_ALGORITHM_SHA512: oid=hpkcs7_env_oid_ecdh_sha512; oid_length=sizeof(hpkcs7_env_oid_ecdh_sha512); break;
            default: return HPKCS7_ERROR_INVALID_PARAMETERS;
            }
        }
    }
    else if(scheme->is_dh)
    {
        oid=hpkcs7_env_oid_dh_esdh; oid_length=sizeof(hpkcs7_env_oid_dh_esdh);
    }
    else if(scheme->is_gost)
    {
        if(scheme->gost_512)
        {
            oid=hpkcs7_env_oid_gost_agree512; oid_length=sizeof(hpkcs7_env_oid_gost_agree512);
        }
        else
        {
            oid=hpkcs7_env_oid_gost_agree256; oid_length=sizeof(hpkcs7_env_oid_gost_agree256);
        }
    }
    else
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_algorithm_identifier_t wrap_algorithm;
    hpkcs7_algorithm_identifier_init(&wrap_algorithm);
    hpkcs7_status_t status=hpkcs7_internal_build_key_wrap_algorithm(scheme->wrap.algorithm,&effective,&wrap_algorithm);
    size_t params_length=0;
    uint8_t *params=NULL;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_encode(&wrap_algorithm,NULL,0,&params_length,&effective);
    }
    if(status==HPKCS7_OK)
    {
        params=(uint8_t *)hmalloc(params_length);
        if(params==NULL)
        {
            status=HPKCS7_ERROR_ALLOCATION;
        }
        else
        {
            size_t encoded_length=params_length;
            status=hpkcs7_algorithm_identifier_encode(&wrap_algorithm,params,encoded_length,&encoded_length,&effective);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_algorithm_identifier_set(algorithm,oid,oid_length,params,encoded_length,&effective);
            }
        }
    }
    if(params!=NULL)
    {
        hsecure_zero(params,params_length);
        hfree(params);
    }
    hpkcs7_algorithm_identifier_free(&wrap_algorithm);
    return status;
}

static void hpkcs7_internal_pbkdf2_params_init(hpkcs7_pbkdf2_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->prf=HPBKDF2_HASH_SHA1;
}

static void hpkcs7_internal_pbkdf2_params_free(hpkcs7_pbkdf2_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    hpkcs7_free_buffer(&params->salt,&params->salt_length);
    memset(params,0,sizeof(*params));
}

static bool hpkcs7_env_pbkdf2_prf_from_oid(const uint8_t *oid,size_t oid_length,hpbkdf2_hash_t *prf)
{
    if(prf==NULL)
    {
        return false;
    }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha1,sizeof(hpkcs7_env_oid_hmac_sha1))) { *prf=HPBKDF2_HASH_SHA1; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha224,sizeof(hpkcs7_env_oid_hmac_sha224))) { *prf=HPBKDF2_HASH_SHA224; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha256,sizeof(hpkcs7_env_oid_hmac_sha256))) { *prf=HPBKDF2_HASH_SHA256; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha384,sizeof(hpkcs7_env_oid_hmac_sha384))) { *prf=HPBKDF2_HASH_SHA384; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha512,sizeof(hpkcs7_env_oid_hmac_sha512))) { *prf=HPBKDF2_HASH_SHA512; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha3_224,sizeof(hpkcs7_env_oid_hmac_sha3_224))) { *prf=HPBKDF2_HASH_SHA3_224; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha3_256,sizeof(hpkcs7_env_oid_hmac_sha3_256))) { *prf=HPBKDF2_HASH_SHA3_256; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha3_384,sizeof(hpkcs7_env_oid_hmac_sha3_384))) { *prf=HPBKDF2_HASH_SHA3_384; return true; }
    if(hpkcs7_env_oid_equals(oid,oid_length,hpkcs7_env_oid_hmac_sha3_512,sizeof(hpkcs7_env_oid_hmac_sha3_512))) { *prf=HPBKDF2_HASH_SHA3_512; return true; }
    return false;
}

static const uint8_t *hpkcs7_env_pbkdf2_prf_oid(hpbkdf2_hash_t prf,size_t *oid_length)
{
    switch(prf)
    {
    case HPBKDF2_HASH_SHA1: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha1); return hpkcs7_env_oid_hmac_sha1;
    case HPBKDF2_HASH_SHA224: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha224); return hpkcs7_env_oid_hmac_sha224;
    case HPBKDF2_HASH_SHA256: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha256); return hpkcs7_env_oid_hmac_sha256;
    case HPBKDF2_HASH_SHA384: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha384); return hpkcs7_env_oid_hmac_sha384;
    case HPBKDF2_HASH_SHA512: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha512); return hpkcs7_env_oid_hmac_sha512;
    case HPBKDF2_HASH_SHA3_224: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha3_224); return hpkcs7_env_oid_hmac_sha3_224;
    case HPBKDF2_HASH_SHA3_256: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha3_256); return hpkcs7_env_oid_hmac_sha3_256;
    case HPBKDF2_HASH_SHA3_384: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha3_384); return hpkcs7_env_oid_hmac_sha3_384;
    case HPBKDF2_HASH_SHA3_512: *oid_length=sizeof(hpkcs7_env_oid_hmac_sha3_512); return hpkcs7_env_oid_hmac_sha3_512;
    default: *oid_length=0; return NULL;
    }
}

static hpkcs7_status_t hpkcs7_internal_parse_pbkdf2_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_pbkdf2_params_t *params)
{
    if((algorithm==NULL) || (params==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_internal_pbkdf2_params_init(params);
    if(!hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_pbkdf2,sizeof(hpkcs7_env_oid_pbkdf2)))
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(!algorithm->has_parameters || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_status_t status=hpkcs7_validate_der_blob(algorithm->parameters,algorithm->parameters_length,&effective);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_tlv_t sequence;
    status=hpkcs7_env_read_single_der(algorithm->parameters,algorithm->parameters_length,&effective,&sequence);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&sequence,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,sequence.value,sequence.value_length,1);
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t salt_tlv;
    status=hpkcs7_cursor_next(&cursor,&salt_tlv);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&salt_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if((salt_tlv.value_length==0) || (salt_tlv.value_length>effective.max_salt_length))
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return (salt_tlv.value_length>effective.max_salt_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_tlv_t iterations_tlv;
    status=hpkcs7_read_integer_tlv(&cursor,&iterations_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    status=hpkcs7_integer_tlv_to_u32(&iterations_tlv,&params->iterations);
    if((status!=HPKCS7_OK) || (params->iterations==0) || ((size_t)params->iterations>effective.max_kdf_iterations))
    {
        hpkcs7_status_t limit_status=(status==HPKCS7_OK && (size_t)params->iterations>effective.max_kdf_iterations)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_INVALID_PARAMETERS;
        hpkcs7_internal_pbkdf2_params_free(params);
        return limit_status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t next_tlv;
        size_t saved_offset=cursor.offset;
        status=hpkcs7_cursor_next(&cursor,&next_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_internal_pbkdf2_params_free(params);
            return status;
        }
        if(hpkcs7_tlv_is_universal(&next_tlv,HASN1_BER_TYPE_TAG_INTEGER,false))
        {
            uint32_t key_length=0;
            status=hpkcs7_integer_tlv_to_u32(&next_tlv,&key_length);
            if((status!=HPKCS7_OK) || (key_length==0) || ((size_t)key_length>effective.max_content_length))
            {
                hpkcs7_internal_pbkdf2_params_free(params);
                return HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            params->key_length=key_length;
            params->has_key_length=true;
        }
        else
        {
            cursor.offset=saved_offset;
        }
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t prf_tlv;
        status=hpkcs7_cursor_next(&cursor,&prf_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&prf_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            hpkcs7_internal_pbkdf2_params_free(params);
            return HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        hpkcs7_algorithm_identifier_t prf_alg;
        hpkcs7_algorithm_identifier_init(&prf_alg);
        status=hpkcs7_algorithm_identifier_parse(prf_tlv.raw,prf_tlv.length,&prf_alg,&effective);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_parameters_absent_or_null(&prf_alg);
        }
        if(status==HPKCS7_OK)
        {
            if(!hpkcs7_env_pbkdf2_prf_from_oid(prf_alg.algorithm.data,prf_alg.algorithm.length,&params->prf))
            {
                status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
            }
        }
        hpkcs7_algorithm_identifier_free(&prf_alg);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_internal_pbkdf2_params_free(params);
            return status;
        }
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_alloc_copy(salt_tlv.value,salt_tlv.value_length,&params->salt);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_internal_pbkdf2_params_free(params);
        return status;
    }
    params->salt_length=salt_tlv.value_length;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_build_pbkdf2_algorithm(hpbkdf2_hash_t prf,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint32_t key_length,bool include_key_length,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if((algorithm==NULL) || (salt==NULL) || (salt_length==0) || (iterations==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if((salt_length>effective.max_salt_length) || ((size_t)iterations>effective.max_kdf_iterations))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(include_key_length && (key_length==0 || (size_t)key_length>effective.max_content_length))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    size_t prf_oid_length=0;
    const uint8_t *prf_oid=hpkcs7_env_pbkdf2_prf_oid(prf,&prf_oid_length);
    if((prf_oid==NULL) || (prf_oid_length==0))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    hpkcs7_status_t status=hpkcs7_buffer_append_tlv(&content,0x04,salt,salt_length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_integer(&content,iterations);
    }
    if((status==HPKCS7_OK) && include_key_length)
    {
        status=hpkcs7_buffer_append_integer(&content,key_length);
    }
    if((status==HPKCS7_OK) && (prf!=HPBKDF2_HASH_SHA1))
    {
        static const uint8_t der_null[]={0x05,0x00};
        hpkcs7_buffer_t prf_content;
        hpkcs7_buffer_init(&prf_content);
        status=hpkcs7_buffer_append_oid(&prf_content,prf_oid,prf_oid_length);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(&prf_content,der_null,sizeof(der_null));
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&content,0x30,prf_content.data,prf_content.length);
        }
        hpkcs7_buffer_free(&prf_content);
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t parameters;
        hpkcs7_buffer_init(&parameters);
        status=hpkcs7_buffer_append_tlv(&parameters,0x30,content.data,content.length);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_algorithm_identifier_set(algorithm,hpkcs7_env_oid_pbkdf2,sizeof(hpkcs7_env_oid_pbkdf2),parameters.data,parameters.length,&effective);
        }
        hpkcs7_buffer_free(&parameters);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_internal_parse_pwri_kek_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *inner)
{
    if((algorithm==NULL) || (inner==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_algorithm_identifier_init(inner);
    if(!hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_pwri_kek,sizeof(hpkcs7_env_oid_pwri_kek)))
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    if(!algorithm->has_parameters || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_status_t status=hpkcs7_algorithm_identifier_parse(algorithm->parameters,algorithm->parameters_length,inner,&effective);
    if(status!=HPKCS7_OK)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    status=hpkcs7_internal_resolve_content_cipher(inner,&effective,&cipher_params);
    if((status!=HPKCS7_OK) || cipher_params.aead)
    {
        hpkcs7_algorithm_identifier_free(inner);
        return (status==HPKCS7_OK)?HPKCS7_ERROR_INVALID_PARAMETERS:status;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_internal_build_pwri_kek_algorithm(const hpkcs7_algorithm_identifier_t *inner,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    if((inner==NULL) || (algorithm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t length=0;
    hpkcs7_status_t status=hpkcs7_algorithm_identifier_encode(inner,NULL,0,&length,&effective);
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
    status=hpkcs7_algorithm_identifier_encode(inner,der,length,&encoded_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_algorithm_identifier_set(algorithm,hpkcs7_env_oid_pwri_kek,sizeof(hpkcs7_env_oid_pwri_kek),der,encoded_length,&effective);
    }
    hsecure_zero(der,length);
    hfree(der);
    return status;
}

static hpkcs7_status_t hpkcs7_env_validate_rsa_kem_parameters(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits)
{
    if(!algorithm->has_parameters || (algorithm->parameters==NULL) || (algorithm->parameters_length==0))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_tlv_t sequence;
    hpkcs7_status_t status=hpkcs7_env_read_single_der(algorithm->parameters,algorithm->parameters_length,limits,&sequence);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&sequence,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,limits);
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,sequence.value,sequence.value_length,1);
    hpkcs7_tlv_t kem_tlv;
    hpkcs7_tlv_t dem_tlv;
    status=hpkcs7_cursor_next(&cursor,&kem_tlv);
    if(status!=HPKCS7_OK)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    status=hpkcs7_cursor_next(&cursor,&dem_tlv);
    if((status!=HPKCS7_OK) || hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_algorithm_identifier_t kem_alg;
    hpkcs7_algorithm_identifier_init(&kem_alg);
    status=hpkcs7_algorithm_identifier_parse(kem_tlv.raw,kem_tlv.length,&kem_alg,limits);
    if((status==HPKCS7_OK) && !hpkcs7_env_algorithm_oid(&kem_alg,hpkcs7_env_oid_kem_rsa,sizeof(hpkcs7_env_oid_kem_rsa)))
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
        status=hpkcs7_env_read_single_der(kem_alg.parameters,kem_alg.parameters_length,limits,&kem_params);
        if((status==HPKCS7_OK) && !hpkcs7_tlv_is_universal(&kem_params,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_cursor_t kem_cursor;
            hpkcs7_cursor_init(&kem_cursor,&state,kem_params.value,kem_params.value_length,2);
            hpkcs7_tlv_t kdf_tlv;
            hpkcs7_tlv_t keylen_tlv;
            status=hpkcs7_cursor_next(&kem_cursor,&kdf_tlv);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_cursor_next(&kem_cursor,&keylen_tlv);
            }
            if((status==HPKCS7_OK) && hpkcs7_cursor_has_more(&kem_cursor))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            hpkcs7_algorithm_identifier_t kdf_alg;
            hpkcs7_algorithm_identifier_init(&kdf_alg);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_algorithm_identifier_parse(kdf_tlv.raw,kdf_tlv.length,&kdf_alg,limits);
            }
            if(status==HPKCS7_OK)
            {
                static const uint8_t oid_kdf2[]={0x2B,0x81,0x05,0x10,0x86,0x48,0x09,0x2C,0x01,0x01};
                static const uint8_t oid_kdf3[]={0x2B,0x81,0x05,0x10,0x86,0x48,0x09,0x2C,0x01,0x02};
                if(!hpkcs7_env_algorithm_oid(&kdf_alg,oid_kdf2,sizeof(oid_kdf2))
                        && !hpkcs7_env_algorithm_oid(&kdf_alg,oid_kdf3,sizeof(oid_kdf3)))
                {
                    status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                }
                else if(!kdf_alg.has_parameters || (kdf_alg.parameters==NULL) || (kdf_alg.parameters_length==0))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
            }
            if(status==HPKCS7_OK)
            {
                hpkcs7_algorithm_identifier_t hash_alg;
                hpkcs7_algorithm_identifier_init(&hash_alg);
                status=hpkcs7_algorithm_identifier_parse(kdf_alg.parameters,kdf_alg.parameters_length,&hash_alg,limits);
                if(status==HPKCS7_OK)
                {
                    hx509_digest_algorithm_t digest=HX509_DIGEST_ALGORITHM_NONE;
                    status=hpkcs7_internal_validate_digest_algorithm(&hash_alg,limits,&digest);
                    if((status==HPKCS7_OK) && !hpkcs7_env_oaep_hash_supported(digest))
                    {
                        status=HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
                    }
                }
                hpkcs7_algorithm_identifier_free(&hash_alg);
            }
            if((status==HPKCS7_OK) && !hpkcs7_tlv_is_universal(&keylen_tlv,HASN1_BER_TYPE_TAG_INTEGER,false))
            {
                status=HPKCS7_ERROR_INVALID_PARAMETERS;
            }
            uint32_t keylen=0;
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_integer_tlv_to_u32(&keylen_tlv,&keylen);
                if((status==HPKCS7_OK) && ((keylen==0) || ((size_t)keylen>limits->max_encrypted_key_length)))
                {
                    status=HPKCS7_ERROR_INVALID_PARAMETERS;
                }
            }
            hpkcs7_algorithm_identifier_free(&kdf_alg);
        }
    }
    hpkcs7_algorithm_identifier_free(&kem_alg);
    if(status!=HPKCS7_OK)
    {
        return (status==HPKCS7_ERROR_ALLOCATION)?status:HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_algorithm_identifier_t dem_alg;
    hpkcs7_algorithm_identifier_init(&dem_alg);
    status=hpkcs7_algorithm_identifier_parse(dem_tlv.raw,dem_tlv.length,&dem_alg,limits);
    if(status==HPKCS7_OK)
    {
        hpkcs7_key_wrap_info_t wrap_info;
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&dem_alg,limits,&wrap_info);
    }
    hpkcs7_algorithm_identifier_free(&dem_alg);
    return status;
}

static hpkcs7_status_t hpkcs7_internal_validate_key_encryption_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits)
{
    if(algorithm==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_status_t oid_status=hpkcs7_oid_validate_content(algorithm->algorithm.data,algorithm->algorithm.length,&effective);
    if(oid_status!=HPKCS7_OK)
    {
        return oid_status;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_rsa_encryption,sizeof(hpkcs7_env_oid_rsa_encryption)))
    {
        return hpkcs7_env_parameters_absent_or_null(algorithm);
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_rsa_oaep,sizeof(hpkcs7_env_oid_rsa_oaep)))
    {
        hpkcs7_oaep_params_t oaep;
        hpkcs7_status_t status=hpkcs7_internal_parse_oaep_algorithm(algorithm,&effective,&oaep);
        hpkcs7_internal_oaep_params_free(&oaep);
        return status;
    }
    if(hpkcs7_env_algorithm_oid(algorithm,hpkcs7_env_oid_rsa_kem,sizeof(hpkcs7_env_oid_rsa_kem)))
    {
        return hpkcs7_env_validate_rsa_kem_parameters(algorithm,&effective);
    }
    hpkcs7_key_wrap_info_t wrap_info;
    hpkcs7_status_t status=hpkcs7_internal_resolve_key_wrap_algorithm(algorithm,&effective,&wrap_info);
    if(status==HPKCS7_ERROR_UNSUPPORTED_ALGORITHM)
    {
        return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
    }
    return status;
}

static hpkcs7_status_t hpkcs7_internal_validate_key_derivation_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits)
{
    if(algorithm==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_pbkdf2_params_t params;
    hpkcs7_status_t status=hpkcs7_internal_parse_pbkdf2_algorithm(algorithm,limits,&params);
    hpkcs7_internal_pbkdf2_params_free(&params);
    return status;
}

/* RecipientInfo */

static void hpkcs7_key_trans_recipient_info_free(hpkcs7_key_trans_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_recipient_identifier_free(&info->rid);
    hpkcs7_algorithm_identifier_free(&info->key_encryption_algorithm);
    hpkcs7_free_buffer(&info->encrypted_key,&info->encrypted_key_length);
    memset(info,0,sizeof(*info));
}

static void hpkcs7_key_agree_recipient_info_free(hpkcs7_key_agree_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_originator_identifier_free(&info->originator);
    hpkcs7_free_buffer(&info->user_keying_material,&info->user_keying_material_length);
    hpkcs7_algorithm_identifier_free(&info->key_encryption_algorithm);
    if(info->recipient_encrypted_keys!=NULL)
    {
        for(size_t i=0; i<info->recipient_encrypted_key_count; i++)
        {
            hpkcs7_recipient_identifier_free(&info->recipient_encrypted_keys[i].rid);
            hpkcs7_free_buffer(&info->recipient_encrypted_keys[i].encrypted_key,&info->recipient_encrypted_keys[i].encrypted_key_length);
        }
        hfree(info->recipient_encrypted_keys);
    }
    memset(info,0,sizeof(*info));
}

static void hpkcs7_kek_recipient_info_free(hpkcs7_kek_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_kek_identifier_free(&info->kekid);
    hpkcs7_algorithm_identifier_free(&info->key_encryption_algorithm);
    hpkcs7_free_buffer(&info->encrypted_key,&info->encrypted_key_length);
    memset(info,0,sizeof(*info));
}

static void hpkcs7_password_recipient_info_free(hpkcs7_password_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_algorithm_identifier_free(&info->key_derivation_algorithm);
    hpkcs7_algorithm_identifier_free(&info->key_encryption_algorithm);
    hpkcs7_free_buffer(&info->encrypted_key,&info->encrypted_key_length);
    memset(info,0,sizeof(*info));
}

void hpkcs7_recipient_info_init(hpkcs7_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_recipient_info_free(hpkcs7_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    switch(info->type)
    {
    case HPKCS7_RECIPIENT_INFO_KEY_TRANS:
        hpkcs7_key_trans_recipient_info_free(&info->content.key_trans);
        break;
    case HPKCS7_RECIPIENT_INFO_KEY_AGREE:
        hpkcs7_key_agree_recipient_info_free(&info->content.key_agree);
        break;
    case HPKCS7_RECIPIENT_INFO_KEK:
        hpkcs7_kek_recipient_info_free(&info->content.kek);
        break;
    case HPKCS7_RECIPIENT_INFO_PASSWORD:
        hpkcs7_password_recipient_info_free(&info->content.password);
        break;
    case HPKCS7_RECIPIENT_INFO_OTHER:
        hpkcs7_kem_recipient_info_free(&info->content.other);
        break;
    default:
        break;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_recipient_info_set_init(hpkcs7_recipient_info_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    memset(set,0,sizeof(*set));
}

void hpkcs7_recipient_info_set_free(hpkcs7_recipient_info_set_t *set)
{
    if(set==NULL)
    {
        return;
    }
    if(set->items!=NULL)
    {
        for(size_t i=0; i<set->count; i++)
        {
            hpkcs7_recipient_info_free(&set->items[i]);
        }
        hfree(set->items);
    }
    memset(set,0,sizeof(*set));
}

static hpkcs7_status_t hpkcs7_env_parse_algorithm_tlv(hpkcs7_parse_state_t *state,hpkcs7_cursor_t *cursor,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm)
{
    (void)state;
    if(!hpkcs7_cursor_has_more(cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t tlv;
    hpkcs7_status_t status=hpkcs7_cursor_next(cursor,&tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!hpkcs7_tlv_is_universal(&tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_algorithm_identifier_t parsed;
    hpkcs7_algorithm_identifier_init(&parsed);
    status=hpkcs7_algorithm_identifier_parse(tlv.raw,tlv.length,&parsed,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_algorithm_identifier_free(&parsed);
        return status;
    }
    *algorithm=parsed;
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parse_octet_string_tlv(hpkcs7_parse_state_t *state,hpkcs7_cursor_t *cursor,const hpkcs7_limits_t *limits,uint8_t **data,size_t *length,bool allow_empty)
{
    (void)state;
    if(!hpkcs7_cursor_has_more(cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t tlv;
    hpkcs7_status_t status=hpkcs7_cursor_next(cursor,&tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!hpkcs7_tlv_is_universal(&tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if((tlv.value_length==0) && !allow_empty)
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(tlv.value_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    if(tlv.value_length>0)
    {
        status=hpkcs7_alloc_copy(tlv.value,tlv.value_length,data);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        *length=tlv.value_length;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parse_encrypted_key_tlv(hpkcs7_parse_state_t *state,hpkcs7_cursor_t *cursor,const hpkcs7_limits_t *limits,uint8_t **data,size_t *length)
{
    (void)state;
    if(!hpkcs7_cursor_has_more(cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t tlv;
    hpkcs7_status_t status=hpkcs7_cursor_next(cursor,&tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(!hpkcs7_tlv_is_universal(&tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(tlv.value_length==0)
    {
        return HPKCS7_ERROR_MISSING;
    }
    if((tlv.value_length>limits->max_encrypted_key_length) || (tlv.value_length>limits->max_content_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_alloc_copy(tlv.value,tlv.value_length,data);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    *length=tlv.value_length;
    return HPKCS7_OK;
}

void hpkcs7_kem_recipient_info_init(hpkcs7_kem_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_kem_recipient_info_free(hpkcs7_kem_recipient_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_recipient_identifier_free(&info->rid);
    hpkcs7_algorithm_identifier_free(&info->kem);
    hpkcs7_free_buffer(&info->kem_ciphertext,&info->kem_ciphertext_length);
    hpkcs7_algorithm_identifier_free(&info->kdf);
    hpkcs7_free_buffer(&info->ukm,&info->ukm_length);
    hpkcs7_algorithm_identifier_free(&info->wrap);
    hpkcs7_free_buffer(&info->encrypted_key,&info->encrypted_key_length);
    memset(info,0,sizeof(*info));
}

static hpkcs7_status_t hpkcs7_env_parse_kem_recipient_info_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *root,size_t depth,const hpkcs7_limits_t *limits,hpkcs7_kem_recipient_info_t *info)
{
    if((state==NULL) || (root==NULL) || (limits==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!hpkcs7_tlv_is_universal(root,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,root->value,root->value_length,depth+1);
    hpkcs7_tlv_t version_tlv;
    hpkcs7_status_t status=hpkcs7_read_integer_tlv(&cursor,&version_tlv);
    uint32_t version=0U;
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_integer_tlv_to_u32(&version_tlv,&version);
    }
    if((status!=HPKCS7_OK) || (version!=0U))
    {
        hpkcs7_kem_recipient_info_free(info);
        return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_MALFORMED;
    }
    info->version=version;
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_kem_recipient_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t rid_tlv;
    status=hpkcs7_cursor_next(&cursor,&rid_tlv);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_parse_recipient_identifier_inner(state,&rid_tlv,limits,false,&info->rid);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&info->kem);
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_kem_algorithm_t kem_algorithm=HPKCS7_KEM_ALGORITHM_NONE;
        status=hpkcs7_internal_resolve_kem_algorithm(&info->kem,limits,&kem_algorithm);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_parse_octet_string_tlv(state,&cursor,limits,&info->kem_ciphertext,&info->kem_ciphertext_length,false);
    }
    if((status==HPKCS7_OK) && (info->kem_ciphertext_length>limits->max_encrypted_key_length))
    {
        status=HPKCS7_ERROR_TOO_LARGE;
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&info->kdf);
    }
    if(status==HPKCS7_OK)
    {
        hx509_digest_algorithm_t kdf_digest=HX509_DIGEST_ALGORITHM_NONE;
        status=hpkcs7_internal_resolve_kem_kdf(&info->kdf,limits,&kdf_digest);
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_tlv_t kek_length_tlv;
        status=hpkcs7_read_integer_tlv(&cursor,&kek_length_tlv);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_integer_tlv_to_u32(&kek_length_tlv,&info->kek_length);
        }
        if((status==HPKCS7_OK) && ((info->kek_length==0U) || (info->kek_length>65535U)))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    if((status==HPKCS7_OK) && hpkcs7_cursor_has_more(&cursor))
    {
        size_t saved_offset=cursor.offset;
        hpkcs7_tlv_t next;
        status=hpkcs7_cursor_next(&cursor,&next);
        if((status==HPKCS7_OK) && hpkcs7_tlv_is_context(&next,0,true))
        {
            hpkcs7_cursor_t ukm_cursor;
            hpkcs7_cursor_init(&ukm_cursor,state,next.value,next.value_length,depth+2);
            status=hpkcs7_env_parse_octet_string_tlv(state,&ukm_cursor,limits,&info->ukm,&info->ukm_length,true);
            if((status==HPKCS7_OK) && hpkcs7_cursor_has_more(&ukm_cursor))
            {
                status=HPKCS7_ERROR_TRAILING_DATA;
            }
            info->has_ukm=(status==HPKCS7_OK);
        }
        else
        {
            cursor.offset=saved_offset;
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&info->wrap);
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_key_wrap_info_t wrap_info;
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&info->wrap,limits,&wrap_info);
        if((status==HPKCS7_OK) && (info->kek_length!=wrap_info.key_length))
        {
            status=HPKCS7_ERROR_INVALID_PARAMETERS;
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_parse_encrypted_key_tlv(state,&cursor,limits,&info->encrypted_key,&info->encrypted_key_length);
    }
    if((status==HPKCS7_OK) && hpkcs7_cursor_has_more(&cursor))
    {
        status=HPKCS7_ERROR_TRAILING_DATA;
    }
    if(status!=HPKCS7_OK)
    {
        hpkcs7_kem_recipient_info_free(info);
    }
    return status;
}

hpkcs7_status_t hpkcs7_kem_recipient_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_kem_recipient_info_t *info)
{
    if(info==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_kem_recipient_info_init(info);
    if((der==NULL) || (der_length==0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_env_parse_kem_recipient_info_tlv(&state,&root,0,&effective,info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_kem_recipient_info_free(info);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_env_parse_kek_identifier_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,const hpkcs7_limits_t *limits,hpkcs7_kek_identifier_t *identifier)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,1);
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t key_id;
    hpkcs7_status_t status=hpkcs7_cursor_next(&cursor,&key_id);
    if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&key_id,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if((key_id.value_length==0) || (key_id.value_length>limits->max_content_length))
    {
        return (key_id.value_length==0)?HPKCS7_ERROR_MISSING:HPKCS7_ERROR_TOO_LARGE;
    }
    status=hpkcs7_alloc_copy(key_id.value,key_id.value_length,&identifier->key_identifier);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_kek_identifier_free(identifier);
        return status;
    }
    identifier->key_identifier_length=key_id.value_length;
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t next;
        status=hpkcs7_cursor_next(&cursor,&next);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_kek_identifier_free(identifier);
            return status;
        }
        if(hpkcs7_tlv_is_universal(&next,HASN1_BER_TYPE_TAG_GENERALIZEDTIME,false))
        {
            status=hpkcs7_env_parse_date_tlv(state,&next,limits,&identifier->date,&identifier->date_length);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_kek_identifier_free(identifier);
                return status;
            }
            identifier->has_date=true;
            if(hpkcs7_cursor_has_more(&cursor))
            {
                status=hpkcs7_cursor_next(&cursor,&next);
                if(status!=HPKCS7_OK)
                {
                    hpkcs7_kek_identifier_free(identifier);
                    return status;
                }
            }
            else
            {
                return HPKCS7_OK;
            }
        }
        status=hpkcs7_env_parse_other_key_attribute(state,&next,limits,&identifier->other,&identifier->other_length);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_kek_identifier_free(identifier);
            return status;
        }
        identifier->has_other=true;
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_kek_identifier_free(identifier);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_parse_recipient_info_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *root,size_t depth,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info)
{
    if((state==NULL) || (root==NULL) || (limits==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint64_t tag=0;
    bool key_trans_choice=false;
    if(hpkcs7_tlv_is_universal(root,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        key_trans_choice=true;
        tag=0;
    }
    else if((root->type.type&0xC0u)==0x80u)
    {
        tag=hasn1_ber_type_tag_get(&root->type);
        if((tag<1U) || (tag>4U) || !root->constructed)
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
    }
    else
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if(key_trans_choice)
    {
        tag=0;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,root->value,root->value_length,depth+1);
    if(tag==4)
    {
        info->type=HPKCS7_RECIPIENT_INFO_OTHER;
        hpkcs7_tlv_t ori_type_tlv;
        hpkcs7_status_t status=hpkcs7_read_oid(&cursor,state,&ori_type_tlv);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if((ori_type_tlv.value_length!=sizeof(hpkcs7_env_oid_ori_kem))
                || (memcmp(ori_type_tlv.value,hpkcs7_env_oid_ori_kem,sizeof(hpkcs7_env_oid_ori_kem))!=0))
        {
            return HPKCS7_ERROR_UNSUPPORTED_ALGORITHM;
        }
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t kem_tlv;
        status=hpkcs7_cursor_next(&cursor,&kem_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&kem_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            return (status==HPKCS7_OK)?HPKCS7_ERROR_UNEXPECTED_TAG:status;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        status=hpkcs7_env_parse_kem_recipient_info_tlv(state,&kem_tlv,depth+1,limits,&info->content.other);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
        }
        return status;
    }
    hpkcs7_tlv_t version_tlv;
    hpkcs7_status_t status=hpkcs7_read_integer_tlv(&cursor,&version_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint32_t version=0;
    status=hpkcs7_integer_tlv_to_u32(&version_tlv,&version);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(tag==0)
    {
        info->type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        hpkcs7_key_trans_recipient_info_t *kt=&info->content.key_trans;
        kt->version=version;
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t rid_tlv;
        status=hpkcs7_cursor_next(&cursor,&rid_tlv);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        status=hpkcs7_env_parse_recipient_identifier_inner(state,&rid_tlv,limits,false,&kt->rid);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if((kt->rid.type==HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL && version!=0)
                || (kt->rid.type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER && version!=2))
        {
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_MALFORMED;
        }
        status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&kt->key_encryption_algorithm);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        status=hpkcs7_internal_validate_key_encryption_algorithm(&kt->key_encryption_algorithm,limits);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        status=hpkcs7_env_parse_encrypted_key_tlv(state,&cursor,limits,&kt->encrypted_key,&kt->encrypted_key_length);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        return HPKCS7_OK;
    }
    if(tag==1)
    {
        info->type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
        hpkcs7_key_agree_recipient_info_t *ka=&info->content.key_agree;
        ka->version=version;
        if(version!=3)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t originator_wrapper;
        status=hpkcs7_cursor_next(&cursor,&originator_wrapper);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_context(&originator_wrapper,0,true))
        {
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        hpkcs7_tlv_t originator_tlv;
        size_t consumed=0;
        status=hpkcs7_read_der_shallow(state,originator_wrapper.value,originator_wrapper.value_length,depth+2,&originator_tlv,&consumed);
        if((status!=HPKCS7_OK) || (consumed!=originator_wrapper.value_length))
        {
            hpkcs7_recipient_info_free(info);
            return (status==HPKCS7_OK)?HPKCS7_ERROR_TRAILING_DATA:status;
        }
        status=hpkcs7_env_parse_originator_inner(state,&originator_tlv,limits,&ka->originator);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_tlv_t next;
            size_t saved_offset=cursor.offset;
            status=hpkcs7_cursor_next(&cursor,&next);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_recipient_info_free(info);
                return status;
            }
            if(hpkcs7_tlv_is_context(&next,1,true))
            {
                hpkcs7_tlv_t ukm_tlv;
                size_t ukm_consumed=0;
                status=hpkcs7_read_der_shallow(state,next.value,next.value_length,depth+2,&ukm_tlv,&ukm_consumed);
                if((status!=HPKCS7_OK) || (ukm_consumed!=next.value_length)
                        || !hpkcs7_tlv_is_universal(&ukm_tlv,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
                {
                    hpkcs7_recipient_info_free(info);
                    return HPKCS7_ERROR_UNEXPECTED_TAG;
                }
                if(ukm_tlv.value_length>limits->max_content_length)
                {
                    hpkcs7_recipient_info_free(info);
                    return HPKCS7_ERROR_TOO_LARGE;
                }
                if(ukm_tlv.value_length>0)
                {
                    status=hpkcs7_alloc_copy(ukm_tlv.value,ukm_tlv.value_length,&ka->user_keying_material);
                    if(status!=HPKCS7_OK)
                    {
                        hpkcs7_recipient_info_free(info);
                        return status;
                    }
                    ka->user_keying_material_length=ukm_tlv.value_length;
                }
                ka->has_user_keying_material=true;
            }
            else
            {
                cursor.offset=saved_offset;
            }
        }
        status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&ka->key_encryption_algorithm);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        hpkcs7_key_agreement_scheme_t scheme;
        status=hpkcs7_internal_resolve_key_agreement_algorithm(&ka->key_encryption_algorithm,limits,&scheme);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t keys_tlv;
        status=hpkcs7_cursor_next(&cursor,&keys_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&keys_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
        {
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        hpkcs7_cursor_t keys_cursor;
        hpkcs7_cursor_init(&keys_cursor,state,keys_tlv.value,keys_tlv.value_length,depth+2);
        size_t capacity=0;
        while(hpkcs7_cursor_has_more(&keys_cursor))
        {
            if((ka->recipient_encrypted_key_count>=limits->max_recipients) || (ka->recipient_encrypted_key_count>=limits->max_elements))
            {
                hpkcs7_recipient_info_free(info);
                return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
            }
            hpkcs7_tlv_t rek_tlv;
            status=hpkcs7_cursor_next(&keys_cursor,&rek_tlv);
            if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_universal(&rek_tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
            {
                hpkcs7_recipient_info_free(info);
                return (status==HPKCS7_OK)?HPKCS7_ERROR_UNEXPECTED_TAG:status;
            }
            hpkcs7_recipient_encrypted_key_t rek;
            memset(&rek,0,sizeof(rek));
            hpkcs7_cursor_t rek_cursor;
            hpkcs7_cursor_init(&rek_cursor,state,rek_tlv.value,rek_tlv.value_length,depth+3);
            if(!hpkcs7_cursor_has_more(&rek_cursor))
            {
                hpkcs7_recipient_identifier_free(&rek.rid);
                hpkcs7_free_buffer(&rek.encrypted_key,&rek.encrypted_key_length);
                hpkcs7_recipient_info_free(info);
                return HPKCS7_ERROR_MISSING;
            }
            hpkcs7_tlv_t rid_tlv;
            status=hpkcs7_cursor_next(&rek_cursor,&rid_tlv);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_recipient_identifier_free(&rek.rid);
                hpkcs7_free_buffer(&rek.encrypted_key,&rek.encrypted_key_length);
                hpkcs7_recipient_info_free(info);
                return status;
            }
            status=hpkcs7_env_parse_recipient_identifier_inner(state,&rid_tlv,limits,true,&rek.rid);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_env_parse_encrypted_key_tlv(state,&rek_cursor,limits,&rek.encrypted_key,&rek.encrypted_key_length);
            }
            if(status==HPKCS7_OK)
            {
                if(hpkcs7_cursor_has_more(&rek_cursor))
                {
                    status=HPKCS7_ERROR_TRAILING_DATA;
                }
            }
            if(status!=HPKCS7_OK)
            {
                hpkcs7_recipient_identifier_free(&rek.rid);
                hpkcs7_free_buffer(&rek.encrypted_key,&rek.encrypted_key_length);
                hpkcs7_recipient_info_free(info);
                return status;
            }
            if(ka->recipient_encrypted_key_count>=capacity)
            {
                size_t new_capacity=(capacity==0)?4:(capacity*2);
                if(new_capacity>limits->max_recipients)
                {
                    new_capacity=limits->max_recipients;
                }
                size_t bytes=0;
                if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_recipient_encrypted_key_t),&bytes))
                {
                    hpkcs7_recipient_identifier_free(&rek.rid);
                    hpkcs7_free_buffer(&rek.encrypted_key,&rek.encrypted_key_length);
                    hpkcs7_recipient_info_free(info);
                    return HPKCS7_ERROR_TOO_LARGE;
                }
                hpkcs7_recipient_encrypted_key_t *items=(hpkcs7_recipient_encrypted_key_t *)hmalloc(bytes);
                if(items==NULL)
                {
                    hpkcs7_recipient_identifier_free(&rek.rid);
                    hpkcs7_free_buffer(&rek.encrypted_key,&rek.encrypted_key_length);
                    hpkcs7_recipient_info_free(info);
                    return HPKCS7_ERROR_ALLOCATION;
                }
                memset(items,0,bytes);
                if(ka->recipient_encrypted_key_count>0)
                {
                    memcpy(items,ka->recipient_encrypted_keys,ka->recipient_encrypted_key_count*sizeof(hpkcs7_recipient_encrypted_key_t));
                }
                if(ka->recipient_encrypted_keys!=NULL)
                {
                    hfree(ka->recipient_encrypted_keys);
                }
                ka->recipient_encrypted_keys=items;
                capacity=new_capacity;
            }
            ka->recipient_encrypted_keys[ka->recipient_encrypted_key_count]=rek;
            ka->recipient_encrypted_key_count++;
        }
        if(ka->recipient_encrypted_key_count==0)
        {
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_MISSING;
        }
        return HPKCS7_OK;
    }
    if(tag==2)
    {
        info->type=HPKCS7_RECIPIENT_INFO_KEK;
        hpkcs7_kek_recipient_info_t *kek=&info->content.kek;
        kek->version=version;
        if(version!=4)
        {
            return HPKCS7_ERROR_MALFORMED;
        }
        if(!hpkcs7_cursor_has_more(&cursor))
        {
            return HPKCS7_ERROR_MISSING;
        }
        hpkcs7_tlv_t kekid_tlv;
        status=hpkcs7_cursor_next(&cursor,&kekid_tlv);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        status=hpkcs7_env_parse_kek_identifier_tlv(state,&kekid_tlv,limits,&kek->kekid);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&kek->key_encryption_algorithm);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        hpkcs7_key_wrap_info_t wrap_info;
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&kek->key_encryption_algorithm,limits,&wrap_info);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        status=hpkcs7_env_parse_encrypted_key_tlv(state,&cursor,limits,&kek->encrypted_key,&kek->encrypted_key_length);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(info);
            return status;
        }
        if(hpkcs7_cursor_has_more(&cursor))
        {
            hpkcs7_recipient_info_free(info);
            return HPKCS7_ERROR_TRAILING_DATA;
        }
        return HPKCS7_OK;
    }
    info->type=HPKCS7_RECIPIENT_INFO_PASSWORD;
    hpkcs7_password_recipient_info_t *pw=&info->content.password;
    pw->version=version;
    if(version!=0)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t next;
        size_t saved_offset=cursor.offset;
        status=hpkcs7_cursor_next(&cursor,&next);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(hpkcs7_tlv_is_context(&next,0,true))
        {
            size_t header_size=hpkcs7_der_header_size(next.value_length);
            size_t total=0;
            if(!hpkcs7_size_add(header_size,next.value_length,&total) || (total>limits->max_input_length))
            {
                hpkcs7_recipient_info_free(info);
                return HPKCS7_ERROR_TOO_LARGE;
            }
            uint8_t *der=(uint8_t *)hmalloc(total);
            if(der==NULL)
            {
                hpkcs7_recipient_info_free(info);
                return HPKCS7_ERROR_ALLOCATION;
            }
            size_t offset=hpkcs7_der_write_header(0x30,next.value_length,der);
            memcpy(der+offset,next.value,next.value_length);
            status=hpkcs7_algorithm_identifier_parse(der,total,&pw->key_derivation_algorithm,limits);
            hsecure_zero(der,total);
            hfree(der);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_recipient_info_free(info);
                return status;
            }
            pw->has_key_derivation_algorithm=true;
        }
        else
        {
            cursor.offset=saved_offset;
        }
    }
    status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&pw->key_encryption_algorithm);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    hpkcs7_algorithm_identifier_t pwri_inner;
    hpkcs7_algorithm_identifier_init(&pwri_inner);
    status=hpkcs7_internal_parse_pwri_kek_algorithm(&pw->key_encryption_algorithm,limits,&pwri_inner);
    hpkcs7_algorithm_identifier_free(&pwri_inner);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    if(!pw->has_key_derivation_algorithm)
    {
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    status=hpkcs7_internal_validate_key_derivation_algorithm(&pw->key_derivation_algorithm,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    status=hpkcs7_env_parse_encrypted_key_tlv(state,&cursor,limits,&pw->encrypted_key,&pw->encrypted_key_length);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
        return status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_recipient_info_free(info);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_recipient_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info)
{
    if(info==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_recipient_info_init(info);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_env_parse_recipient_info_tlv(&state,&root,0,&effective,info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_recipient_info_free(info);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_env_buffer_append_algorithm(hpkcs7_buffer_t *buffer,const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits)
{
    size_t length=0;
    hpkcs7_status_t status=hpkcs7_algorithm_identifier_encode(algorithm,NULL,0,&length,limits);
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
    status=hpkcs7_algorithm_identifier_encode(algorithm,der,length,&encoded_length,limits);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append(buffer,der,encoded_length);
    }
    hsecure_zero(der,length);
    hfree(der);
    return status;
}

static hpkcs7_status_t hpkcs7_env_encode_kem_recipient_info(const hpkcs7_kem_recipient_info_t *info,const hpkcs7_limits_t *limits,hpkcs7_buffer_t *output)
{
    if((info==NULL) || (limits==NULL) || (output==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(info->version!=0U)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if((info->kem_ciphertext==NULL) || (info->kem_ciphertext_length==0U)
            || (info->kem_ciphertext_length>limits->max_encrypted_key_length)
            || (info->kem_ciphertext_length>limits->max_content_length))
    {
        return (info->kem_ciphertext_length>limits->max_encrypted_key_length ||
                info->kem_ciphertext_length>limits->max_content_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_MISSING;
    }
    if((info->encrypted_key==NULL) || (info->encrypted_key_length==0U)
            || (info->encrypted_key_length>limits->max_encrypted_key_length)
            || (info->encrypted_key_length>limits->max_content_length))
    {
        return (info->encrypted_key_length>limits->max_encrypted_key_length ||
                info->encrypted_key_length>limits->max_content_length)?HPKCS7_ERROR_TOO_LARGE:HPKCS7_ERROR_MISSING;
    }
    if((info->kek_length==0U) || (info->kek_length>65535U))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(!info->has_ukm && ((info->ukm!=NULL) || (info->ukm_length!=0U)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(info->has_ukm && (info->ukm_length>0U) && (info->ukm==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(info->ukm_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_kem_algorithm_t kem_algorithm=HPKCS7_KEM_ALGORITHM_NONE;
    hpkcs7_status_t status=hpkcs7_internal_resolve_kem_algorithm(&info->kem,limits,&kem_algorithm);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hx509_digest_algorithm_t kdf_digest=HX509_DIGEST_ALGORITHM_NONE;
    status=hpkcs7_internal_resolve_kem_kdf(&info->kdf,limits,&kdf_digest);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_key_wrap_info_t wrap_info;
    status=hpkcs7_internal_resolve_key_wrap_algorithm(&info->wrap,limits,&wrap_info);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(info->kek_length!=wrap_info.key_length)
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    status=hpkcs7_buffer_append_integer(&content,0U);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_encode_recipient_identifier_inner(&content,&info->rid,false,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_buffer_append_algorithm(&content,&info->kem,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&content,0x04,info->kem_ciphertext,info->kem_ciphertext_length);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_buffer_append_algorithm(&content,&info->kdf,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_integer(&content,info->kek_length);
    }
    if((status==HPKCS7_OK) && info->has_ukm)
    {
        hpkcs7_buffer_t ukm;
        hpkcs7_buffer_init(&ukm);
        status=hpkcs7_buffer_append_tlv(&ukm,0x04,info->ukm,info->ukm_length);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_tlv(&content,0xA0,ukm.data,ukm.length);
        }
        hpkcs7_buffer_free(&ukm);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_buffer_append_algorithm(&content,&info->wrap,limits);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&content,0x04,info->encrypted_key,info->encrypted_key_length);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

hpkcs7_status_t hpkcs7_kem_recipient_info_encode(const hpkcs7_kem_recipient_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((info==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((output==NULL) && (output_capacity!=0U))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_buffer_t encoded;
    hpkcs7_buffer_init(&encoded);
    hpkcs7_status_t status=hpkcs7_env_encode_kem_recipient_info(info,&effective,&encoded);
    if(status==HPKCS7_OK)
    {
        if(output==NULL)
        {
            *output_length=encoded.length;
        }
        else if(output_capacity<encoded.length)
        {
            *output_length=encoded.length;
            status=HPKCS7_ERROR_BUFFER_TOO_SMALL;
        }
        else
        {
            memcpy(output,encoded.data,encoded.length);
            *output_length=encoded.length;
        }
    }
    hpkcs7_buffer_free(&encoded);
    return status;
}

static hpkcs7_status_t hpkcs7_env_encode_kek_identifier(hpkcs7_buffer_t *output,const hpkcs7_kek_identifier_t *identifier,const hpkcs7_limits_t *limits)
{
    if((output==NULL) || (identifier==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((identifier->key_identifier==NULL) || (identifier->key_identifier_length==0))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(identifier->key_identifier_length>limits->max_content_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    hpkcs7_status_t status=hpkcs7_buffer_append_tlv(&content,0x04,identifier->key_identifier,identifier->key_identifier_length);
    if((status==HPKCS7_OK) && identifier->has_date)
    {
        if((identifier->date==NULL) || (identifier->date_length==0))
        {
            status=HPKCS7_ERROR_MISSING;
        }
        else if(identifier->date_length>limits->max_content_length)
        {
            status=HPKCS7_ERROR_TOO_LARGE;
        }
        else
        {
            hpkcs7_tlv_t date_tlv;
            status=hpkcs7_env_read_single_der(identifier->date,identifier->date_length,limits,&date_tlv);
            if((status==HPKCS7_OK) && (!hpkcs7_tlv_is_universal(&date_tlv,HASN1_BER_TYPE_TAG_GENERALIZEDTIME,false)
                    || !hpkcs7_internal_time_tlv_valid(&date_tlv)))
            {
                status=HPKCS7_ERROR_INVALID_ARGUMENT;
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append(&content,identifier->date,identifier->date_length);
            }
        }
    }
    else if(!identifier->has_date && ((identifier->date!=NULL) || (identifier->date_length!=0)))
    {
        status=HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if((status==HPKCS7_OK) && identifier->has_other)
    {
        status=hpkcs7_env_encode_other_key_attribute(&content,identifier->other,identifier->other_length,limits);
    }
    else if(!identifier->has_other && ((identifier->other!=NULL) || (identifier->other_length!=0)))
    {
        status=HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_env_append_encrypted_key(hpkcs7_buffer_t *buffer,const uint8_t *key,size_t key_length,const hpkcs7_limits_t *limits)
{
    if((key==NULL) || (key_length==0))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if((key_length>limits->max_encrypted_key_length) || (key_length>limits->max_content_length))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    return hpkcs7_buffer_append_tlv(buffer,0x04,key,key_length);
}

hpkcs7_status_t hpkcs7_recipient_info_encode(const hpkcs7_recipient_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((info==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    hpkcs7_status_t status=HPKCS7_OK;
    uint8_t tag=0;
    switch(info->type)
    {
    case HPKCS7_RECIPIENT_INFO_KEY_TRANS:
    {
        const hpkcs7_key_trans_recipient_info_t *kt=&info->content.key_trans;
        if((kt->rid.type==HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL && kt->version!=0)
                || (kt->rid.type==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER && kt->version!=2))
        {
            status=HPKCS7_ERROR_MALFORMED;
            break;
        }
        status=hpkcs7_internal_validate_key_encryption_algorithm(&kt->key_encryption_algorithm,&effective);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_integer(&content,kt->version);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_encode_recipient_identifier_inner(&content,&kt->rid,false,&effective);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_buffer_append_algorithm(&content,&kt->key_encryption_algorithm,&effective);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_append_encrypted_key(&content,kt->encrypted_key,kt->encrypted_key_length,&effective);
        }
        tag=0x30;
    }
    break;
    case HPKCS7_RECIPIENT_INFO_KEY_AGREE:
    {
        const hpkcs7_key_agree_recipient_info_t *ka=&info->content.key_agree;
        if(ka->version!=3)
        {
            status=HPKCS7_ERROR_MALFORMED;
            break;
        }
        if(ka->recipient_encrypted_key_count==0 || ka->recipient_encrypted_keys==NULL)
        {
            status=HPKCS7_ERROR_MISSING;
            break;
        }
        if(ka->recipient_encrypted_key_count>effective.max_recipients)
        {
            status=HPKCS7_ERROR_TOO_MANY_ELEMENTS;
            break;
        }
        hpkcs7_key_agreement_scheme_t scheme;
        status=hpkcs7_internal_resolve_key_agreement_algorithm(&ka->key_encryption_algorithm,&effective,&scheme);
        if(status!=HPKCS7_OK)
        {
            break;
        }
        status=hpkcs7_buffer_append_integer(&content,3U);
        if(status==HPKCS7_OK)
        {
            hpkcs7_buffer_t originator;
            hpkcs7_buffer_init(&originator);
            status=hpkcs7_env_encode_originator_inner(&originator,&ka->originator,&effective);
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&content,0xA0,originator.data,originator.length);
            }
            hpkcs7_buffer_free(&originator);
        }
        if((status==HPKCS7_OK) && ka->has_user_keying_material)
        {
            if((ka->user_keying_material==NULL) || (ka->user_keying_material_length==0))
            {
                status=HPKCS7_ERROR_MISSING;
            }
            else if(ka->user_keying_material_length>effective.max_content_length)
            {
                status=HPKCS7_ERROR_TOO_LARGE;
            }
            else
            {
                hpkcs7_buffer_t ukm;
                hpkcs7_buffer_init(&ukm);
                status=hpkcs7_buffer_append_tlv(&ukm,0x04,ka->user_keying_material,ka->user_keying_material_length);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append_tlv(&content,0xA1,ukm.data,ukm.length);
                }
                hpkcs7_buffer_free(&ukm);
            }
        }
        else if(!ka->has_user_keying_material && ((ka->user_keying_material!=NULL) || (ka->user_keying_material_length!=0)))
        {
            status=HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_buffer_append_algorithm(&content,&ka->key_encryption_algorithm,&effective);
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_buffer_t keys;
            hpkcs7_buffer_init(&keys);
            for(size_t i=0; (status==HPKCS7_OK) && (i<ka->recipient_encrypted_key_count); i++)
            {
                const hpkcs7_recipient_encrypted_key_t *rek=&ka->recipient_encrypted_keys[i];
                hpkcs7_buffer_t one;
                hpkcs7_buffer_init(&one);
                status=hpkcs7_env_encode_recipient_identifier_inner(&one,&rek->rid,true,&effective);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_env_append_encrypted_key(&one,rek->encrypted_key,rek->encrypted_key_length,&effective);
                }
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append_tlv(&keys,0x30,one.data,one.length);
                }
                hpkcs7_buffer_free(&one);
            }
            if(status==HPKCS7_OK)
            {
                status=hpkcs7_buffer_append_tlv(&content,0x30,keys.data,keys.length);
            }
            hpkcs7_buffer_free(&keys);
        }
        tag=0xA1;
    }
    break;
    case HPKCS7_RECIPIENT_INFO_KEK:
    {
        const hpkcs7_kek_recipient_info_t *kek=&info->content.kek;
        if(kek->version!=4)
        {
            status=HPKCS7_ERROR_MALFORMED;
            break;
        }
        hpkcs7_key_wrap_info_t wrap_info;
        status=hpkcs7_internal_resolve_key_wrap_algorithm(&kek->key_encryption_algorithm,&effective,&wrap_info);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_integer(&content,4U);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_encode_kek_identifier(&content,&kek->kekid,&effective);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_buffer_append_algorithm(&content,&kek->key_encryption_algorithm,&effective);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_append_encrypted_key(&content,kek->encrypted_key,kek->encrypted_key_length,&effective);
        }
        tag=0xA2;
    }
    break;
    case HPKCS7_RECIPIENT_INFO_PASSWORD:
    {
        const hpkcs7_password_recipient_info_t *pw=&info->content.password;
        if(pw->version!=0)
        {
            status=HPKCS7_ERROR_MALFORMED;
            break;
        }
        if(!pw->has_key_derivation_algorithm)
        {
            status=HPKCS7_ERROR_MISSING;
            break;
        }
        hpkcs7_algorithm_identifier_t inner;
        hpkcs7_algorithm_identifier_init(&inner);
        status=hpkcs7_internal_parse_pwri_kek_algorithm(&pw->key_encryption_algorithm,&effective,&inner);
        hpkcs7_algorithm_identifier_free(&inner);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_internal_validate_key_derivation_algorithm(&pw->key_derivation_algorithm,&effective);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_integer(&content,0U);
        }
        if(status==HPKCS7_OK)
        {
            size_t length=0;
            status=hpkcs7_algorithm_identifier_encode(&pw->key_derivation_algorithm,NULL,0,&length,&effective);
            if(status==HPKCS7_OK)
            {
                uint8_t *der=(uint8_t *)hmalloc(length);
                if(der==NULL)
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    size_t encoded_length=length;
                    status=hpkcs7_algorithm_identifier_encode(&pw->key_derivation_algorithm,der,length,&encoded_length,&effective);
                    if((status==HPKCS7_OK) && (encoded_length<2 || der[0]!=0x30))
                    {
                        status=HPKCS7_ERROR_MALFORMED;
                    }
                    if(status==HPKCS7_OK)
                    {
                        der[0]=0xA0;
                        status=hpkcs7_buffer_append(&content,der,encoded_length);
                    }
                    hsecure_zero(der,length);
                    hfree(der);
                }
            }
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_buffer_append_algorithm(&content,&pw->key_encryption_algorithm,&effective);
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_env_append_encrypted_key(&content,pw->encrypted_key,pw->encrypted_key_length,&effective);
        }
        tag=0xA3;
    }
    break;
    case HPKCS7_RECIPIENT_INFO_OTHER:
    {
        const hpkcs7_kem_recipient_info_t *kem=&info->content.other;
        hpkcs7_buffer_t kem_der;
        hpkcs7_buffer_init(&kem_der);
        status=hpkcs7_env_encode_kem_recipient_info(kem,&effective,&kem_der);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append_oid(&content,hpkcs7_env_oid_ori_kem,sizeof(hpkcs7_env_oid_ori_kem));
        }
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(&content,kem_der.data,kem_der.length);
        }
        hpkcs7_buffer_free(&kem_der);
        tag=0xA4;
    }
    break;
    default:
        status=HPKCS7_ERROR_UNSUPPORTED;
        break;
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t result;
        hpkcs7_buffer_init(&result);
        status=hpkcs7_buffer_append_tlv(&result,tag,content.data,content.length);
        if(status==HPKCS7_OK)
        {
            *output_length=result.length;
            if(output==NULL)
            {
                hpkcs7_buffer_free(&result);
                hpkcs7_buffer_free(&content);
                return HPKCS7_OK;
            }
            if(output_capacity<result.length)
            {
                hpkcs7_buffer_free(&result);
                hpkcs7_buffer_free(&content);
                return HPKCS7_ERROR_BUFFER_TOO_SMALL;
            }
            memcpy(output,result.data,result.length);
        }
        hpkcs7_buffer_free(&result);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

static hpkcs7_status_t hpkcs7_env_recipient_set_grow(hpkcs7_recipient_info_set_t *set,size_t *capacity,size_t limit)
{
    if(set==NULL || capacity==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(set->count>=*capacity)
    {
        size_t new_capacity=(*capacity==0)?4:(*capacity*2);
        if(new_capacity>limit)
        {
            new_capacity=limit;
        }
        if(new_capacity<=*capacity)
        {
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        size_t bytes=0;
        if(!hpkcs7_size_mul(new_capacity,sizeof(hpkcs7_recipient_info_t),&bytes))
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
        hpkcs7_recipient_info_t *items=(hpkcs7_recipient_info_t *)hmalloc(bytes);
        if(items==NULL)
        {
            return HPKCS7_ERROR_ALLOCATION;
        }
        memset(items,0,bytes);
        if(set->count>0)
        {
            memcpy(items,set->items,set->count*sizeof(hpkcs7_recipient_info_t));
        }
        if(set->items!=NULL)
        {
            hfree(set->items);
        }
        set->items=items;
        *capacity=new_capacity;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_recipient_info_set_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_set_t *set)
{
    if(set==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_recipient_info_set_init(set);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!hpkcs7_tlv_is_universal(&root,HASN1_BER_TYPE_TAG_SET,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,root.value,root.value_length,1);
    size_t capacity=0;
    while(hpkcs7_cursor_has_more(&cursor))
    {
        if(set->count>=effective.max_recipients)
        {
            hpkcs7_recipient_info_set_free(set);
            return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
        }
        hpkcs7_tlv_t item_tlv;
        status=hpkcs7_cursor_next(&cursor,&item_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_set_free(set);
            return status;
        }
        hpkcs7_recipient_info_t info;
        hpkcs7_recipient_info_init(&info);
        status=hpkcs7_env_parse_recipient_info_tlv(&state,&item_tlv,1,&effective,&info);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(&info);
            hpkcs7_recipient_info_set_free(set);
            return status;
        }
        status=hpkcs7_env_recipient_set_grow(set,&capacity,effective.max_recipients);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_recipient_info_free(&info);
            hpkcs7_recipient_info_set_free(set);
            return status;
        }
        set->items[set->count]=info;
        set->count++;
    }
    if(set->count==0)
    {
        hpkcs7_recipient_info_set_free(set);
        return HPKCS7_ERROR_MISSING;
    }
    return HPKCS7_OK;
}

typedef struct
{
    uint8_t *data;
    size_t length;
} hpkcs7_env_item_t;

hpkcs7_status_t hpkcs7_recipient_info_set_encode(const hpkcs7_recipient_info_set_t *set,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((set==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if((set->count==0) || (set->items==NULL))
    {
        return HPKCS7_ERROR_MISSING;
    }
    if(set->count>effective.max_recipients)
    {
        return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
    }
    size_t array_bytes=0;
    if(!hpkcs7_size_mul(set->count,sizeof(hpkcs7_env_item_t),&array_bytes))
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_env_item_t *items=(hpkcs7_env_item_t *)hmalloc(array_bytes);
    if(items==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memset(items,0,array_bytes);
    hpkcs7_status_t status=HPKCS7_OK;
    for(size_t i=0; (status==HPKCS7_OK) && (i<set->count); i++)
    {
        status=hpkcs7_recipient_info_encode(&set->items[i],NULL,0,&items[i].length,&effective);
        if(status==HPKCS7_OK)
        {
            items[i].data=(uint8_t *)hmalloc(items[i].length);
            if(items[i].data==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            else
            {
                size_t length=items[i].length;
                status=hpkcs7_recipient_info_encode(&set->items[i],items[i].data,length,&length,&effective);
            }
        }
    }
    if(status==HPKCS7_OK)
    {
        for(size_t i=1; i<set->count; i++)
        {
            hpkcs7_env_item_t current=items[i];
            size_t j=i;
            while(j>0)
            {
                if(hpkcs7_der_compare(items[j-1].data,items[j-1].length,current.data,current.length)<=0)
                {
                    break;
                }
                items[j]=items[j-1];
                j--;
            }
            items[j]=current;
        }
        hpkcs7_buffer_t set_content;
        hpkcs7_buffer_init(&set_content);
        for(size_t i=0; (status==HPKCS7_OK) && (i<set->count); i++)
        {
            status=hpkcs7_buffer_append(&set_content,items[i].data,items[i].length);
        }
        if(status==HPKCS7_OK)
        {
            hpkcs7_buffer_t result;
            hpkcs7_buffer_init(&result);
            status=hpkcs7_buffer_append_tlv(&result,0x31,set_content.data,set_content.length);
            if(status==HPKCS7_OK)
            {
                *output_length=result.length;
                if(output==NULL)
                {
                    hpkcs7_buffer_free(&result);
                    hpkcs7_buffer_free(&set_content);
                    for(size_t i=0; i<set->count; i++)
                    {
                        if(items[i].data!=NULL)
                        {
                            hsecure_zero(items[i].data,items[i].length);
                            hfree(items[i].data);
                        }
                    }
                    hfree(items);
                    return HPKCS7_OK;
                }
                if(output_capacity<result.length)
                {
                    status=HPKCS7_ERROR_BUFFER_TOO_SMALL;
                }
                else
                {
                    memcpy(output,result.data,result.length);
                }
            }
            hpkcs7_buffer_free(&result);
        }
        hpkcs7_buffer_free(&set_content);
    }
    for(size_t i=0; i<set->count; i++)
    {
        if(items[i].data!=NULL)
        {
            hsecure_zero(items[i].data,items[i].length);
            hfree(items[i].data);
        }
    }
    hfree(items);
    return status;
}

/* OriginatorInfo与EncryptedContentInfo */

void hpkcs7_originator_info_init(hpkcs7_originator_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_originator_info_free(hpkcs7_originator_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_certificate_set_free(&info->certificates);
    hpkcs7_revocation_set_free(&info->crls);
    memset(info,0,sizeof(*info));
}

static hpkcs7_status_t hpkcs7_env_parse_originator_info_wrapper(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *wrapper,const hpkcs7_limits_t *limits,hpkcs7_originator_info_t *info)
{
    if((state==NULL) || (wrapper==NULL) || (limits==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!hpkcs7_tlv_is_context(wrapper,0,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,wrapper->value,wrapper->value_length,1);
    bool found=false;
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t next;
        size_t saved=cursor.offset;
        hpkcs7_status_t status=hpkcs7_cursor_next(&cursor,&next);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
        if(hpkcs7_tlv_is_context(&next,0,true))
        {
            status=hpkcs7_certificate_set_parse(next.raw,next.length,limits,&info->certificates);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_originator_info_free(info);
                return status;
            }
            if(info->certificates.count>limits->max_certificates)
            {
                hpkcs7_originator_info_free(info);
                return HPKCS7_ERROR_TOO_MANY_ELEMENTS;
            }
            info->has_certificates=true;
            found=true;
        }
        else
        {
            cursor.offset=saved;
        }
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t next;
        size_t saved=cursor.offset;
        hpkcs7_status_t status=hpkcs7_cursor_next(&cursor,&next);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_originator_info_free(info);
            return status;
        }
        if(hpkcs7_tlv_is_context(&next,1,true))
        {
            status=hpkcs7_revocation_set_parse(next.raw,next.length,limits,&info->crls);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_originator_info_free(info);
                return status;
            }
            info->has_crls=true;
            found=true;
        }
        else
        {
            cursor.offset=saved;
        }
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_originator_info_free(info);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    if(!found)
    {
        hpkcs7_originator_info_free(info);
        return HPKCS7_ERROR_MISSING;
    }
    return HPKCS7_OK;
}

static hpkcs7_status_t hpkcs7_env_encode_originator_info_wrapper(hpkcs7_buffer_t *output,const hpkcs7_originator_info_t *info,const hpkcs7_limits_t *limits)
{
    if((output==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!info->has_certificates && ((info->certificates.count!=0) || (info->certificates.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!info->has_crls && ((info->crls.count!=0) || (info->crls.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!info->has_certificates && !info->has_crls)
    {
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    hpkcs7_status_t status=HPKCS7_OK;
    if(info->has_certificates)
    {
        if((info->certificates.count==0) || (info->certificates.items==NULL))
        {
            status=HPKCS7_ERROR_MISSING;
        }
        if(status==HPKCS7_OK)
        {
            size_t length=0;
            status=hpkcs7_certificate_set_encode(&info->certificates,NULL,0,&length,limits);
            if(status==HPKCS7_OK)
            {
                uint8_t *der=(uint8_t *)hmalloc(length);
                if(der==NULL)
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    size_t encoded_length=length;
                    status=hpkcs7_certificate_set_encode(&info->certificates,der,length,&encoded_length,limits);
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_buffer_append(&content,der,encoded_length);
                    }
                    hsecure_zero(der,length);
                    hfree(der);
                }
            }
        }
    }
    if((status==HPKCS7_OK) && info->has_crls)
    {
        if((info->crls.count==0) || (info->crls.items==NULL))
        {
            status=HPKCS7_ERROR_MISSING;
        }
        if(status==HPKCS7_OK)
        {
            size_t length=0;
            status=hpkcs7_revocation_set_encode(&info->crls,NULL,0,&length,limits);
            if(status==HPKCS7_OK)
            {
                uint8_t *der=(uint8_t *)hmalloc(length);
                if(der==NULL)
                {
                    status=HPKCS7_ERROR_ALLOCATION;
                }
                else
                {
                    size_t encoded_length=length;
                    status=hpkcs7_revocation_set_encode(&info->crls,der,length,&encoded_length,limits);
                    if(status==HPKCS7_OK)
                    {
                        status=hpkcs7_buffer_append(&content,der,encoded_length);
                    }
                    hsecure_zero(der,length);
                    hfree(der);
                }
            }
        }
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0xA0,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

void hpkcs7_encrypted_content_info_init(hpkcs7_encrypted_content_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    memset(info,0,sizeof(*info));
}

void hpkcs7_encrypted_content_info_free(hpkcs7_encrypted_content_info_t *info)
{
    if(info==NULL)
    {
        return;
    }
    hpkcs7_oid_free(&info->content_type);
    hpkcs7_algorithm_identifier_free(&info->content_encryption_algorithm);
    hpkcs7_free_buffer(&info->encrypted_content,&info->encrypted_content_length);
    memset(info,0,sizeof(*info));
}

static hpkcs7_status_t hpkcs7_env_parse_encrypted_content_info_tlv(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth,const hpkcs7_limits_t *limits,hpkcs7_encrypted_content_info_t *info)
{
    if((state==NULL) || (tlv==NULL) || (limits==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!hpkcs7_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,state,tlv->value,tlv->value_length,depth+1);
    hpkcs7_tlv_t oid_tlv;
    hpkcs7_status_t status=hpkcs7_read_oid(&cursor,state,&oid_tlv);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_oid_copy(&info->content_type,oid_tlv.value,oid_tlv.value_length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_content_type_from_oid(info->content_type.data,info->content_type.length)==HPKCS7_CONTENT_TYPE_UNKNOWN)
    {
        hpkcs7_encrypted_content_info_free(info);
        return HPKCS7_ERROR_UNKNOWN_OID;
    }
    status=hpkcs7_env_parse_algorithm_tlv(state,&cursor,limits,&info->content_encryption_algorithm);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_encrypted_content_info_free(info);
        return status;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    status=hpkcs7_internal_resolve_content_cipher(&info->content_encryption_algorithm,limits,&cipher_params);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_encrypted_content_info_free(info);
        return status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t encrypted_tlv;
        status=hpkcs7_cursor_next(&cursor,&encrypted_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_encrypted_content_info_free(info);
            return status;
        }
        if(!hpkcs7_tlv_is_context(&encrypted_tlv,0,false))
        {
            hpkcs7_encrypted_content_info_free(info);
            return HPKCS7_ERROR_UNEXPECTED_TAG;
        }
        if(encrypted_tlv.value_length>limits->max_content_length)
        {
            hpkcs7_encrypted_content_info_free(info);
            return HPKCS7_ERROR_TOO_LARGE;
        }
        if(encrypted_tlv.value_length>0)
        {
            status=hpkcs7_alloc_copy(encrypted_tlv.value,encrypted_tlv.value_length,&info->encrypted_content);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_encrypted_content_info_free(info);
                return status;
            }
            info->encrypted_content_length=encrypted_tlv.value_length;
        }
        info->has_encrypted_content=true;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_encrypted_content_info_free(info);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_encrypted_content_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_encrypted_content_info_t *info)
{
    if(info==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_encrypted_content_info_init(info);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_parse_state_t state;
    hpkcs7_state_init(&state,&effective);
    hpkcs7_tlv_t root;
    size_t consumed=0;
    hpkcs7_status_t status=hpkcs7_validate_der_prefix(&state,der,der_length,0,&root,&consumed);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(consumed!=der_length)
    {
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    status=hpkcs7_env_parse_encrypted_content_info_tlv(&state,&root,0,&effective,info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_encrypted_content_info_free(info);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_env_encode_encrypted_content_info_buffer(hpkcs7_buffer_t *output,const hpkcs7_encrypted_content_info_t *info,const hpkcs7_limits_t *limits)
{
    if((output==NULL) || (info==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_status_t status=hpkcs7_oid_validate_content(info->content_type.data,info->content_type.length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(hpkcs7_content_type_from_oid(info->content_type.data,info->content_type.length)==HPKCS7_CONTENT_TYPE_UNKNOWN)
    {
        return HPKCS7_ERROR_UNKNOWN_OID;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    status=hpkcs7_internal_resolve_content_cipher(&info->content_encryption_algorithm,limits,&cipher_params);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(info->has_encrypted_content)
    {
        if((info->encrypted_content==NULL) && (info->encrypted_content_length!=0))
        {
            return HPKCS7_ERROR_INVALID_ARGUMENT;
        }
        if(info->encrypted_content_length>limits->max_content_length)
        {
            return HPKCS7_ERROR_TOO_LARGE;
        }
    }
    else if((info->encrypted_content!=NULL) || (info->encrypted_content_length!=0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_buffer_t content;
    hpkcs7_buffer_init(&content);
    status=hpkcs7_buffer_append_oid(&content,info->content_type.data,info->content_type.length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_env_buffer_append_algorithm(&content,&info->content_encryption_algorithm,limits);
    }
    if((status==HPKCS7_OK) && info->has_encrypted_content)
    {
        status=hpkcs7_buffer_append_tlv(&content,0x80,info->encrypted_content,info->encrypted_content_length);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(output,0x30,content.data,content.length);
    }
    hpkcs7_buffer_free(&content);
    return status;
}

hpkcs7_status_t hpkcs7_encrypted_content_info_encode(const hpkcs7_encrypted_content_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((info==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    hpkcs7_buffer_t buffer;
    hpkcs7_buffer_init(&buffer);
    hpkcs7_status_t status=hpkcs7_env_encode_encrypted_content_info_buffer(&buffer,info,&effective);
    if(status==HPKCS7_OK)
    {
        *output_length=buffer.length;
        if(output==NULL)
        {
            hpkcs7_buffer_free(&buffer);
            return HPKCS7_OK;
        }
        if(output_capacity<buffer.length)
        {
            status=HPKCS7_ERROR_BUFFER_TOO_SMALL;
        }
        else
        {
            memcpy(output,buffer.data,buffer.length);
        }
    }
    hpkcs7_buffer_free(&buffer);
    return status;
}

static hpkcs7_status_t hpkcs7_env_parse_implicit_attributes(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,uint64_t tag,const hpkcs7_limits_t *limits,hpkcs7_attributes_t *attributes)
{
    (void)state;
    if((tlv==NULL) || (limits==NULL) || (attributes==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!hpkcs7_tlv_is_context(tlv,tag,true))
    {
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    if((tlv->length<2) || (tlv->length>limits->max_input_length))
    {
        return (tlv->length<2)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *temporary=(uint8_t *)hmalloc(tlv->length);
    if(temporary==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    memcpy(temporary,tlv->raw,tlv->length);
    temporary[0]=0x31;
    hpkcs7_status_t status=hpkcs7_attributes_parse(temporary,tlv->length,limits,attributes);
    hsecure_zero(temporary,tlv->length);
    hfree(temporary);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    status=hpkcs7_internal_validate_unsigned_attributes(attributes,limits);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_attributes_free(attributes);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_env_encode_implicit_attributes(hpkcs7_buffer_t *output,const hpkcs7_attributes_t *attributes,uint8_t tag,const hpkcs7_limits_t *limits)
{
    return hpkcs7_internal_encode_attributes_der(attributes,tag,output,limits);
}

/* EnvelopedData/AuthEnvelopedData/EncryptedData */

static uint32_t hpkcs7_env_max_u32(uint32_t a,uint32_t b)
{
    return (a>b)?a:b;
}

static uint32_t hpkcs7_env_originator_version(const hpkcs7_originator_info_t *info)
{
    uint32_t required=2;
    if(info==NULL)
    {
        return 0;
    }
    if(info->has_certificates)
    {
        for(size_t i=0; i<info->certificates.count; i++)
        {
            hpkcs7_certificate_choice_type_t type=info->certificates.items[i].type;
            if(type==HPKCS7_CERTIFICATE_CHOICE_OTHER)
            {
                return 4;
            }
            if(type==HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V2)
            {
                required=hpkcs7_env_max_u32(required,3);
            }
        }
    }
    if(info->has_crls)
    {
        for(size_t i=0; i<info->crls.count; i++)
        {
            if(info->crls.items[i].type==HPKCS7_REVOCATION_CHOICE_OTHER)
            {
                return 4;
            }
        }
    }
    return required;
}

static uint32_t hpkcs7_env_required_version(const hpkcs7_enveloped_data_t *data,const hpkcs7_limits_t *limits)
{
    uint32_t required=0;
    if(data->has_originator_info)
    {
        required=hpkcs7_env_max_u32(required,hpkcs7_env_originator_version(&data->originator_info));
    }
    if(data->has_unprotected_attributes)
    {
        required=hpkcs7_env_max_u32(required,2);
    }
    for(size_t i=0; i<data->recipient_infos.count; i++)
    {
        const hpkcs7_recipient_info_t *ri=&data->recipient_infos.items[i];
        if((ri->type==HPKCS7_RECIPIENT_INFO_PASSWORD) || (ri->type==HPKCS7_RECIPIENT_INFO_OTHER))
        {
            required=hpkcs7_env_max_u32(required,3);
        }
        else if(ri->type==HPKCS7_RECIPIENT_INFO_KEY_TRANS)
        {
            if(ri->content.key_trans.version!=0)
            {
                required=hpkcs7_env_max_u32(required,2);
            }
        }
        else
        {
            required=hpkcs7_env_max_u32(required,2);
        }
    }
    (void)limits;
    return required;
}

void hpkcs7_enveloped_data_init(hpkcs7_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return;
    }
    memset(data,0,sizeof(*data));
}

void hpkcs7_enveloped_data_free(hpkcs7_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return;
    }
    hpkcs7_originator_info_free(&data->originator_info);
    hpkcs7_recipient_info_set_free(&data->recipient_infos);
    hpkcs7_encrypted_content_info_free(&data->encrypted_content_info);
    hpkcs7_attributes_free(&data->unprotected_attributes);
    memset(data,0,sizeof(*data));
}

void hpkcs7_auth_enveloped_data_init(hpkcs7_auth_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return;
    }
    memset(data,0,sizeof(*data));
}

void hpkcs7_auth_enveloped_data_free(hpkcs7_auth_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return;
    }
    hpkcs7_originator_info_free(&data->originator_info);
    hpkcs7_recipient_info_set_free(&data->recipient_infos);
    hpkcs7_encrypted_content_info_free(&data->encrypted_content_info);
    hpkcs7_attributes_free(&data->auth_attributes);
    hpkcs7_free_buffer(&data->mac,&data->mac_length);
    hpkcs7_attributes_free(&data->unprotected_attributes);
    memset(data,0,sizeof(*data));
}

void hpkcs7_encrypted_data_init(hpkcs7_encrypted_data_t *data)
{
    if(data==NULL)
    {
        return;
    }
    memset(data,0,sizeof(*data));
}

void hpkcs7_encrypted_data_free(hpkcs7_encrypted_data_t *data)
{
    if(data==NULL)
    {
        return;
    }
    hpkcs7_encrypted_content_info_free(&data->encrypted_content_info);
    hpkcs7_attributes_free(&data->unprotected_attributes);
    memset(data,0,sizeof(*data));
}

static hpkcs7_status_t hpkcs7_env_unwrap_content_info(const uint8_t *der,size_t der_length,hpkcs7_content_type_t expected,const hpkcs7_limits_t *limits,hpkcs7_content_info_t *content_info,hpkcs7_tlv_t *inner,hpkcs7_parse_state_t *state)
{
    if((der==NULL) || (der_length==0) || (limits==NULL) || (content_info==NULL) || (inner==NULL) || (state==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_content_info_init(content_info);
    hpkcs7_status_t status=hpkcs7_content_info_parse(der,der_length,limits,content_info);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(content_info->known_type!=expected)
    {
        hpkcs7_content_info_free(content_info);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    hpkcs7_state_init(state,limits);
    size_t consumed=0;
    status=hpkcs7_read_der_shallow(state,content_info->content,content_info->content_length,0,inner,&consumed);
    if((status!=HPKCS7_OK) || (consumed!=content_info->content_length))
    {
        hpkcs7_content_info_free(content_info);
        return (status==HPKCS7_OK)?HPKCS7_ERROR_TRAILING_DATA:status;
    }
    if(!hpkcs7_tlv_is_universal(inner,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        hpkcs7_content_info_free(content_info);
        return HPKCS7_ERROR_UNEXPECTED_TAG;
    }
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_enveloped_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_enveloped_data_init(data);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_info_t content_info;
    hpkcs7_tlv_t inner_tlv;
    hpkcs7_parse_state_t state;
    hpkcs7_status_t status=hpkcs7_env_unwrap_content_info(der,der_length,HPKCS7_CONTENT_TYPE_ENVELOPED_DATA,&effective,&content_info,&inner_tlv,&state);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,inner_tlv.value,inner_tlv.value_length,1);
    hpkcs7_tlv_t version_tlv;
    status=hpkcs7_read_integer_tlv(&cursor,&version_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        return status;
    }
    status=hpkcs7_integer_tlv_to_u32(&version_tlv,&data->version);
    if((status!=HPKCS7_OK) || ((data->version!=0) && (data->version!=2) && (data->version!=3) && (data->version!=4)))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_MALFORMED;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t next;
        size_t saved=cursor.offset;
        status=hpkcs7_cursor_next(&cursor,&next);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_enveloped_data_free(data);
            return status;
        }
        if(hpkcs7_tlv_is_context(&next,0,true))
        {
            status=hpkcs7_env_parse_originator_info_wrapper(&state,&next,&effective,&data->originator_info);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_content_info_free(&content_info);
                hpkcs7_enveloped_data_free(data);
                return status;
            }
            data->has_originator_info=true;
        }
        else
        {
            cursor.offset=saved;
        }
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t recipients_tlv;
    status=hpkcs7_cursor_next(&cursor,&recipients_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return status;
    }
    status=hpkcs7_recipient_info_set_parse(recipients_tlv.raw,recipients_tlv.length,&effective,&data->recipient_infos);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return status;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t eci_tlv;
    status=hpkcs7_cursor_next(&cursor,&eci_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return status;
    }
    status=hpkcs7_env_parse_encrypted_content_info_tlv(&state,&eci_tlv,1,&effective,&data->encrypted_content_info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return status;
    }
    if(!data->encrypted_content_info.has_encrypted_content)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    status=hpkcs7_internal_resolve_content_cipher(&data->encrypted_content_info.content_encryption_algorithm,&effective,&cipher_params);
    if((status!=HPKCS7_OK) || cipher_params.aead)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return (status==HPKCS7_OK)?HPKCS7_ERROR_UNSUPPORTED_ALGORITHM:status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t attrs_tlv;
        status=hpkcs7_cursor_next(&cursor,&attrs_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_context(&attrs_tlv,1,true))
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_enveloped_data_free(data);
            return (status==HPKCS7_OK)?HPKCS7_ERROR_UNEXPECTED_TAG:status;
        }
        status=hpkcs7_env_parse_implicit_attributes(&state,&attrs_tlv,1,&effective,&data->unprotected_attributes);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_enveloped_data_free(data);
            return status;
        }
        data->has_unprotected_attributes=true;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    uint32_t required=hpkcs7_env_required_version(data,&effective);
    if(data->version<required)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_enveloped_data_free(data);
        return HPKCS7_ERROR_MALFORMED;
    }
    hpkcs7_content_info_free(&content_info);
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_enveloped_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_enveloped_data_init(data);
    if((pem==NULL) || (pem_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_pem_decode(pem,pem_length,expected_label,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((der_length==0) || (der_length>effective.max_input_length))
    {
        return (der_length==0)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_pem_decode(pem,pem_length,expected_label,der,der_length,&der_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_enveloped_data_parse(der,der_length,&effective,data);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_enveloped_data_free(data);
    }
    return status;
}

static hpkcs7_status_t hpkcs7_env_encode_content_info_der(const hpkcs7_content_info_t *ci,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    hpkcs7_content_info_t local=*ci;
    local.known_type=hpkcs7_content_type_from_oid(local.content_type.data,local.content_type.length);
    return hpkcs7_content_info_encode(&local,output,output_capacity,output_length,limits);
}

hpkcs7_status_t hpkcs7_enveloped_data_encode(const hpkcs7_enveloped_data_t *data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if((data->version!=0) && (data->version!=2) && (data->version!=3) && (data->version!=4))
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(!data->has_originator_info && ((data->originator_info.certificates.count!=0) || (data->originator_info.certificates.items!=NULL)
            || (data->originator_info.crls.count!=0) || (data->originator_info.crls.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    uint32_t required=hpkcs7_env_required_version(data,&effective);
    if(data->version<required)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    hpkcs7_buffer_t inner;
    hpkcs7_buffer_init(&inner);
    hpkcs7_status_t status=hpkcs7_buffer_append_integer(&inner,data->version);
    if((status==HPKCS7_OK) && data->has_originator_info)
    {
        status=hpkcs7_env_encode_originator_info_wrapper(&inner,&data->originator_info,&effective);
    }
    if(status==HPKCS7_OK)
    {
        size_t length=0;
        status=hpkcs7_recipient_info_set_encode(&data->recipient_infos,NULL,0,&length,&effective);
        if(status==HPKCS7_OK)
        {
            uint8_t *encoded=(uint8_t *)hmalloc(length);
            if(encoded==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            else
            {
                size_t encoded_length=length;
                status=hpkcs7_recipient_info_set_encode(&data->recipient_infos,encoded,length,&encoded_length,&effective);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append(&inner,encoded,encoded_length);
                }
                hsecure_zero(encoded,length);
                hfree(encoded);
            }
        }
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t eci;
        hpkcs7_buffer_init(&eci);
        status=hpkcs7_env_encode_encrypted_content_info_buffer(&eci,&data->encrypted_content_info,&effective);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(&inner,eci.data,eci.length);
        }
        hpkcs7_buffer_free(&eci);
    }
    if((status==HPKCS7_OK) && data->has_unprotected_attributes)
    {
        status=hpkcs7_env_encode_implicit_attributes(&inner,&data->unprotected_attributes,0xA1,&effective);
    }
    else if(!data->has_unprotected_attributes && ((data->unprotected_attributes.count!=0) || (data->unprotected_attributes.items!=NULL)))
    {
        status=HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t sequence;
        hpkcs7_buffer_init(&sequence);
        status=hpkcs7_buffer_append_tlv(&sequence,0x30,inner.data,inner.length);
        if(status==HPKCS7_OK)
        {
            hpkcs7_content_info_t ci;
            memset(&ci,0,sizeof(ci));
            ci.content_type.data=(uint8_t *)hpkcs7_env_oid_enveloped_data;
            ci.content_type.length=sizeof(hpkcs7_env_oid_enveloped_data);
            ci.has_content=true;
            ci.content=sequence.data;
            ci.content_length=sequence.length;
            status=hpkcs7_env_encode_content_info_der(&ci,output,output_capacity,output_length,&effective);
        }
        hpkcs7_buffer_free(&sequence);
    }
    hpkcs7_buffer_free(&inner);
    return status;
}

hpkcs7_status_t hpkcs7_enveloped_data_encode_pem(const hpkcs7_enveloped_data_t *data,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (pem_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_enveloped_data_encode(data,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    size_t encoded_length=der_length;
    status=hpkcs7_enveloped_data_encode(data,der,der_length,&encoded_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_pem_encode(der,encoded_length,(label!=NULL)?label:"CMS",pem,pem_capacity,pem_length);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    return status;
}

hpkcs7_status_t hpkcs7_auth_enveloped_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_auth_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_auth_enveloped_data_init(data);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_info_t content_info;
    hpkcs7_tlv_t inner_tlv;
    hpkcs7_parse_state_t state;
    hpkcs7_status_t status=hpkcs7_env_unwrap_content_info(der,der_length,HPKCS7_CONTENT_TYPE_AUTH_ENVELOPED_DATA,&effective,&content_info,&inner_tlv,&state);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,inner_tlv.value,inner_tlv.value_length,1);
    hpkcs7_tlv_t version_tlv;
    status=hpkcs7_read_integer_tlv(&cursor,&version_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        return status;
    }
    status=hpkcs7_integer_tlv_to_u32(&version_tlv,&data->version);
    if((status!=HPKCS7_OK) || (data->version!=0))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_MALFORMED;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t next;
        size_t saved=cursor.offset;
        status=hpkcs7_cursor_next(&cursor,&next);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_auth_enveloped_data_free(data);
            return status;
        }
        if(hpkcs7_tlv_is_context(&next,0,true))
        {
            status=hpkcs7_env_parse_originator_info_wrapper(&state,&next,&effective,&data->originator_info);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_content_info_free(&content_info);
                hpkcs7_auth_enveloped_data_free(data);
                return status;
            }
            data->has_originator_info=true;
        }
        else
        {
            cursor.offset=saved;
        }
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t recipients_tlv;
    status=hpkcs7_cursor_next(&cursor,&recipients_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return status;
    }
    status=hpkcs7_recipient_info_set_parse(recipients_tlv.raw,recipients_tlv.length,&effective,&data->recipient_infos);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return status;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t eci_tlv;
    status=hpkcs7_cursor_next(&cursor,&eci_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return status;
    }
    status=hpkcs7_env_parse_encrypted_content_info_tlv(&state,&eci_tlv,1,&effective,&data->encrypted_content_info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return status;
    }
    if(!data->encrypted_content_info.has_encrypted_content)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    status=hpkcs7_internal_resolve_content_cipher(&data->encrypted_content_info.content_encryption_algorithm,&effective,&cipher_params);
    if((status!=HPKCS7_OK) || !cipher_params.aead)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return (status==HPKCS7_OK)?HPKCS7_ERROR_INVALID_PARAMETERS:status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t attrs_tlv;
        size_t saved=cursor.offset;
        status=hpkcs7_cursor_next(&cursor,&attrs_tlv);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_auth_enveloped_data_free(data);
            return status;
        }
        if(hpkcs7_tlv_is_context(&attrs_tlv,1,true))
        {
            status=hpkcs7_env_parse_implicit_attributes(&state,&attrs_tlv,1,&effective,&data->auth_attributes);
            if(status!=HPKCS7_OK)
            {
                hpkcs7_content_info_free(&content_info);
                hpkcs7_auth_enveloped_data_free(data);
                return status;
            }
            data->has_auth_attributes=true;
        }
        else
        {
            cursor.offset=saved;
        }
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    status=hpkcs7_env_parse_octet_string_tlv(&state,&cursor,&effective,&data->mac,&data->mac_length,false);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return status;
    }
    if(data->mac_length!=cipher_params.tag_length)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t attrs_tlv;
        status=hpkcs7_cursor_next(&cursor,&attrs_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_context(&attrs_tlv,2,true))
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_auth_enveloped_data_free(data);
            return (status==HPKCS7_OK)?HPKCS7_ERROR_UNEXPECTED_TAG:status;
        }
        status=hpkcs7_env_parse_implicit_attributes(&state,&attrs_tlv,2,&effective,&data->unprotected_attributes);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_auth_enveloped_data_free(data);
            return status;
        }
        data->has_unprotected_attributes=true;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_auth_enveloped_data_free(data);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    hpkcs7_content_info_free(&content_info);
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_auth_enveloped_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_auth_enveloped_data_t *data)
{
    if(data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_auth_enveloped_data_init(data);
    if((pem==NULL) || (pem_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_pem_decode(pem,pem_length,expected_label,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((der_length==0) || (der_length>effective.max_input_length))
    {
        return (der_length==0)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_pem_decode(pem,pem_length,expected_label,der,der_length,&der_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_auth_enveloped_data_parse(der,der_length,&effective,data);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_auth_enveloped_data_free(data);
    }
    return status;
}

hpkcs7_status_t hpkcs7_auth_enveloped_data_encode(const hpkcs7_auth_enveloped_data_t *data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(data->version!=0)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(!data->has_originator_info && ((data->originator_info.certificates.count!=0) || (data->originator_info.certificates.items!=NULL)
            || (data->originator_info.crls.count!=0) || (data->originator_info.crls.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    hpkcs7_status_t status=hpkcs7_internal_resolve_content_cipher(&data->encrypted_content_info.content_encryption_algorithm,&effective,&cipher_params);
    if((status!=HPKCS7_OK) || !cipher_params.aead)
    {
        return (status==HPKCS7_OK)?HPKCS7_ERROR_INVALID_PARAMETERS:status;
    }
    if((data->mac==NULL) || (data->mac_length==0) || (data->mac_length!=cipher_params.tag_length))
    {
        return HPKCS7_ERROR_INVALID_PARAMETERS;
    }
    if(!data->has_auth_attributes && ((data->auth_attributes.count!=0) || (data->auth_attributes.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(!data->has_unprotected_attributes && ((data->unprotected_attributes.count!=0) || (data->unprotected_attributes.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    if(data->has_auth_attributes)
    {
        status=hpkcs7_internal_validate_unsigned_attributes(&data->auth_attributes,&effective);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    if(data->has_unprotected_attributes)
    {
        status=hpkcs7_internal_validate_unsigned_attributes(&data->unprotected_attributes,&effective);
        if(status!=HPKCS7_OK)
        {
            return status;
        }
    }
    hpkcs7_buffer_t inner;
    hpkcs7_buffer_init(&inner);
    status=hpkcs7_buffer_append_integer(&inner,0U);
    if((status==HPKCS7_OK) && data->has_originator_info)
    {
        status=hpkcs7_env_encode_originator_info_wrapper(&inner,&data->originator_info,&effective);
    }
    if(status==HPKCS7_OK)
    {
        size_t length=0;
        status=hpkcs7_recipient_info_set_encode(&data->recipient_infos,NULL,0,&length,&effective);
        if(status==HPKCS7_OK)
        {
            uint8_t *encoded=(uint8_t *)hmalloc(length);
            if(encoded==NULL)
            {
                status=HPKCS7_ERROR_ALLOCATION;
            }
            else
            {
                size_t encoded_length=length;
                status=hpkcs7_recipient_info_set_encode(&data->recipient_infos,encoded,length,&encoded_length,&effective);
                if(status==HPKCS7_OK)
                {
                    status=hpkcs7_buffer_append(&inner,encoded,encoded_length);
                }
                hsecure_zero(encoded,length);
                hfree(encoded);
            }
        }
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t eci;
        hpkcs7_buffer_init(&eci);
        status=hpkcs7_env_encode_encrypted_content_info_buffer(&eci,&data->encrypted_content_info,&effective);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(&inner,eci.data,eci.length);
        }
        hpkcs7_buffer_free(&eci);
    }
    if((status==HPKCS7_OK) && data->has_auth_attributes)
    {
        status=hpkcs7_env_encode_implicit_attributes(&inner,&data->auth_attributes,0xA1,&effective);
    }
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_buffer_append_tlv(&inner,0x04,data->mac,data->mac_length);
    }
    if((status==HPKCS7_OK) && data->has_unprotected_attributes)
    {
        status=hpkcs7_env_encode_implicit_attributes(&inner,&data->unprotected_attributes,0xA2,&effective);
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t sequence;
        hpkcs7_buffer_init(&sequence);
        status=hpkcs7_buffer_append_tlv(&sequence,0x30,inner.data,inner.length);
        if(status==HPKCS7_OK)
        {
            hpkcs7_content_info_t ci;
            memset(&ci,0,sizeof(ci));
            ci.content_type.data=(uint8_t *)hpkcs7_env_oid_auth_enveloped_data;
            ci.content_type.length=sizeof(hpkcs7_env_oid_auth_enveloped_data);
            ci.has_content=true;
            ci.content=sequence.data;
            ci.content_length=sequence.length;
            status=hpkcs7_env_encode_content_info_der(&ci,output,output_capacity,output_length,&effective);
        }
        hpkcs7_buffer_free(&sequence);
    }
    hpkcs7_buffer_free(&inner);
    return status;
}

hpkcs7_status_t hpkcs7_auth_enveloped_data_encode_pem(const hpkcs7_auth_enveloped_data_t *data,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (pem_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_auth_enveloped_data_encode(data,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    size_t encoded_length=der_length;
    status=hpkcs7_auth_enveloped_data_encode(data,der,der_length,&encoded_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_pem_encode(der,encoded_length,(label!=NULL)?label:"CMS",pem,pem_capacity,pem_length);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    return status;
}

hpkcs7_status_t hpkcs7_encrypted_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_encrypted_data_t *data)
{
    if(data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_encrypted_data_init(data);
    if((der==NULL) || (der_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if(der_length>effective.max_input_length)
    {
        return HPKCS7_ERROR_TOO_LARGE;
    }
    hpkcs7_content_info_t content_info;
    hpkcs7_tlv_t inner_tlv;
    hpkcs7_parse_state_t state;
    hpkcs7_status_t status=hpkcs7_env_unwrap_content_info(der,der_length,HPKCS7_CONTENT_TYPE_ENCRYPTED_DATA,&effective,&content_info,&inner_tlv,&state);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_cursor_t cursor;
    hpkcs7_cursor_init(&cursor,&state,inner_tlv.value,inner_tlv.value_length,1);
    hpkcs7_tlv_t version_tlv;
    status=hpkcs7_read_integer_tlv(&cursor,&version_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        return status;
    }
    status=hpkcs7_integer_tlv_to_u32(&version_tlv,&data->version);
    if((status!=HPKCS7_OK) || ((data->version!=0) && (data->version!=2)))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return (status!=HPKCS7_OK)?status:HPKCS7_ERROR_MALFORMED;
    }
    if(!hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_tlv_t eci_tlv;
    status=hpkcs7_cursor_next(&cursor,&eci_tlv);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return status;
    }
    status=hpkcs7_env_parse_encrypted_content_info_tlv(&state,&eci_tlv,1,&effective,&data->encrypted_content_info);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return status;
    }
    if(!data->encrypted_content_info.has_encrypted_content)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return HPKCS7_ERROR_MISSING;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    status=hpkcs7_internal_resolve_content_cipher(&data->encrypted_content_info.content_encryption_algorithm,&effective,&cipher_params);
    if((status!=HPKCS7_OK) || cipher_params.aead)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return (status==HPKCS7_OK)?HPKCS7_ERROR_UNSUPPORTED_ALGORITHM:status;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_tlv_t attrs_tlv;
        status=hpkcs7_cursor_next(&cursor,&attrs_tlv);
        if((status!=HPKCS7_OK) || !hpkcs7_tlv_is_context(&attrs_tlv,1,true))
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_encrypted_data_free(data);
            return (status==HPKCS7_OK)?HPKCS7_ERROR_UNEXPECTED_TAG:status;
        }
        status=hpkcs7_env_parse_implicit_attributes(&state,&attrs_tlv,1,&effective,&data->unprotected_attributes);
        if(status!=HPKCS7_OK)
        {
            hpkcs7_content_info_free(&content_info);
            hpkcs7_encrypted_data_free(data);
            return status;
        }
        data->has_unprotected_attributes=true;
    }
    if(hpkcs7_cursor_has_more(&cursor))
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return HPKCS7_ERROR_TRAILING_DATA;
    }
    uint32_t required=data->has_unprotected_attributes?2U:0U;
    if(data->version<required)
    {
        hpkcs7_content_info_free(&content_info);
        hpkcs7_encrypted_data_free(data);
        return HPKCS7_ERROR_MALFORMED;
    }
    hpkcs7_content_info_free(&content_info);
    return HPKCS7_OK;
}

hpkcs7_status_t hpkcs7_encrypted_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_encrypted_data_t *data)
{
    if(data==NULL)
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_encrypted_data_init(data);
    if((pem==NULL) || (pem_length==0))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_pem_decode(pem,pem_length,expected_label,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if((der_length==0) || (der_length>effective.max_input_length))
    {
        return (der_length==0)?HPKCS7_ERROR_MALFORMED:HPKCS7_ERROR_TOO_LARGE;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    status=hpkcs7_pem_decode(pem,pem_length,expected_label,der,der_length,&der_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_encrypted_data_parse(der,der_length,&effective,data);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_encrypted_data_free(data);
    }
    return status;
}

hpkcs7_status_t hpkcs7_encrypted_data_encode(const hpkcs7_encrypted_data_t *data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (output_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    if((data->version!=0) && (data->version!=2))
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    uint32_t required=data->has_unprotected_attributes?2U:0U;
    if(data->version<required)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(!data->has_unprotected_attributes && ((data->unprotected_attributes.count!=0) || (data->unprotected_attributes.items!=NULL)))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_content_cipher_params_t cipher_params;
    hpkcs7_status_t status=hpkcs7_internal_resolve_content_cipher(&data->encrypted_content_info.content_encryption_algorithm,&effective,&cipher_params);
    if((status!=HPKCS7_OK) || cipher_params.aead)
    {
        return (status==HPKCS7_OK)?HPKCS7_ERROR_UNSUPPORTED_ALGORITHM:status;
    }
    hpkcs7_buffer_t inner;
    hpkcs7_buffer_init(&inner);
    status=hpkcs7_buffer_append_integer(&inner,data->version);
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t eci;
        hpkcs7_buffer_init(&eci);
        status=hpkcs7_env_encode_encrypted_content_info_buffer(&eci,&data->encrypted_content_info,&effective);
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_buffer_append(&inner,eci.data,eci.length);
        }
        hpkcs7_buffer_free(&eci);
    }
    if((status==HPKCS7_OK) && data->has_unprotected_attributes)
    {
        status=hpkcs7_env_encode_implicit_attributes(&inner,&data->unprotected_attributes,0xA1,&effective);
    }
    if(status==HPKCS7_OK)
    {
        hpkcs7_buffer_t sequence;
        hpkcs7_buffer_init(&sequence);
        status=hpkcs7_buffer_append_tlv(&sequence,0x30,inner.data,inner.length);
        if(status==HPKCS7_OK)
        {
            hpkcs7_content_info_t ci;
            memset(&ci,0,sizeof(ci));
            ci.content_type.data=(uint8_t *)hpkcs7_env_oid_encrypted_data;
            ci.content_type.length=sizeof(hpkcs7_env_oid_encrypted_data);
            ci.has_content=true;
            ci.content=sequence.data;
            ci.content_length=sequence.length;
            status=hpkcs7_env_encode_content_info_der(&ci,output,output_capacity,output_length,&effective);
        }
        hpkcs7_buffer_free(&sequence);
    }
    hpkcs7_buffer_free(&inner);
    return status;
}

hpkcs7_status_t hpkcs7_encrypted_data_encode_pem(const hpkcs7_encrypted_data_t *data,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length,const hpkcs7_limits_t *limits)
{
    if((data==NULL) || (pem_length==NULL))
    {
        return HPKCS7_ERROR_INVALID_ARGUMENT;
    }
    hpkcs7_limits_t effective=hpkcs7_env_limits(limits);
    size_t der_length=0;
    hpkcs7_status_t status=hpkcs7_encrypted_data_encode(data,NULL,0,&der_length,&effective);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    uint8_t *der=(uint8_t *)hmalloc(der_length);
    if(der==NULL)
    {
        return HPKCS7_ERROR_ALLOCATION;
    }
    size_t encoded_length=der_length;
    status=hpkcs7_encrypted_data_encode(data,der,der_length,&encoded_length,&effective);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_pem_encode(der,encoded_length,(label!=NULL)?label:"CMS",pem,pem_capacity,pem_length);
    }
    hsecure_zero(der,der_length);
    hfree(der);
    return status;
}
