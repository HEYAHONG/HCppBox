/***************************************************************
 * Name:      hx509.c
 * Purpose:   实现hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"
#include "../hsha.h"
#include "../hmd5.h"
#include "../hsm3.h"
#include "../hrsa.h"
#include "../hsecurezero.h"
#include "../hecdsa.h"
#include "../hconstanttime.h"
#include "../hdsa.h"
#include "../hrsa/hpss.h"
#include "../hsm2.h"
#include "../heddsa.h"
#include "../hmldsa.h"
#include "../hslhdsa.h"
#include "../hlms.h"
#include "../hgost.h"

typedef struct
{
    const uint8_t *data;
    size_t length;
} hx509_cursor_t;

typedef struct
{
    hasn1_ber_type_t type;
    const uint8_t *raw;
    const uint8_t *value;
    size_t length;
    size_t value_length;
} hx509_tlv_t;

static bool hx509_cursor_next(hx509_cursor_t *cursor,hx509_tlv_t *tlv)
{
    if((cursor == NULL) || (tlv == NULL) || (cursor->length == 0))
    {
        return false;
    }
    size_t type_length = hasn1_ber_type_get(&tlv->type,cursor->data,cursor->length);
    if((type_length == 0) || (type_length >= cursor->length))
    {
        return false;
    }
    if(cursor->data[type_length] == 0x80)
    {
        return false;
    }
    if((cursor->data[type_length]&0x80)!=0)
    {
        size_t count=(size_t)(cursor->data[type_length]&0x7f);
        if((count==0) || (count>sizeof(size_t)) || ((type_length+1+count)>cursor->length))
        {
            return false;
        }
        if((cursor->data[type_length+1]==0) || ((count==1) && (cursor->data[type_length+1]<0x80)))
        {
            return false;
        }
    }
    hasn1_ber_length_t length;
    size_t length_length = hasn1_ber_length_get(&length,cursor->data,cursor->length);
    if(length_length == 0)
    {
        return false;
    }
    size_t header_length = type_length+length_length;
    if((header_length > cursor->length) || (length.length > (uint64_t)(cursor->length-header_length)))
    {
        return false;
    }
    tlv->raw = cursor->data;
    tlv->value = cursor->data+header_length;
    tlv->value_length = (size_t)length.length;
    tlv->length = header_length+tlv->value_length;
    cursor->data += tlv->length;
    cursor->length -= tlv->length;
    return true;
}

static bool hx509_tlv_is_sequence(const hx509_tlv_t *tlv)
{
    return (hasn1_ber_type_class_get(&tlv->type) == HASN1_BER_TYPE_CLASS_UNIVERSAL)
           && (hasn1_ber_type_tag_get(&tlv->type) == HASN1_BER_TYPE_TAG_SEQUENCE)
           && (hasn1_ber_type_p_c_get(&tlv->type) == HASN1_BER_TYPE_CONSTRUCTED);
}

static bool hx509_tlv_is_oid(const hx509_tlv_t *tlv)
{
    return (hasn1_ber_type_class_get(&tlv->type) == HASN1_BER_TYPE_CLASS_UNIVERSAL)
           && (hasn1_ber_type_tag_get(&tlv->type) == HASN1_BER_TYPE_TAG_IDENTIFIER)
           && (hasn1_ber_type_p_c_get(&tlv->type) == HASN1_BER_TYPE_PRIMITIVE);
}

static bool hx509_tlv_is_integer(const hx509_tlv_t *tlv)
{
    return (hasn1_ber_type_class_get(&tlv->type) == HASN1_BER_TYPE_CLASS_UNIVERSAL)
           && (hasn1_ber_type_tag_get(&tlv->type) == HASN1_BER_TYPE_TAG_INTEGER)
           && (hasn1_ber_type_p_c_get(&tlv->type) == HASN1_BER_TYPE_PRIMITIVE);
}

static bool hx509_tlv_is_octet_string(const hx509_tlv_t *tlv)
{
    return (hasn1_ber_type_class_get(&tlv->type) == HASN1_BER_TYPE_CLASS_UNIVERSAL)
           && (hasn1_ber_type_tag_get(&tlv->type) == HASN1_BER_TYPE_TAG_OCTETSTRING)
           && (hasn1_ber_type_p_c_get(&tlv->type) == HASN1_BER_TYPE_PRIMITIVE);
}

static bool hx509_tlv_is_null(const hx509_tlv_t *tlv)
{
    return (hasn1_ber_type_class_get(&tlv->type) == HASN1_BER_TYPE_CLASS_UNIVERSAL)
           && (hasn1_ber_type_tag_get(&tlv->type) == HASN1_BER_TYPE_TAG_NULL)
           && (hasn1_ber_type_p_c_get(&tlv->type) == HASN1_BER_TYPE_PRIMITIVE);
}

static bool hx509_oid_equals(const uint8_t *value,size_t value_length,const uint8_t *oid,size_t oid_length)
{
    return (value_length == oid_length) && (memcmp(value,oid,oid_length) == 0);
}

static bool hx509_tlv_oid_equals(const hx509_tlv_t *tlv,const uint8_t *oid,size_t oid_length)
{
    return hx509_tlv_is_oid(tlv) && hx509_oid_equals(tlv->value,tlv->value_length,oid,oid_length);
}

static bool hx509_algorithm_identifier_parse(const hasn1_file_pem_slice_t *algorithm,const uint8_t **oid,size_t *oid_length,hx509_tlv_t *parameters,bool *has_parameters)
{
    if((algorithm==NULL) || (algorithm->data==NULL) || (oid==NULL) || (oid_length==NULL) || (parameters==NULL) || (has_parameters==NULL))
    {
        return false;
    }
    hx509_cursor_t cursor={algorithm->data,algorithm->length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hx509_cursor_t algorithm_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t oid_tlv;
    if(!hx509_cursor_next(&algorithm_cursor,&oid_tlv) || !hx509_tlv_is_oid(&oid_tlv))
    {
        return false;
    }
    *oid=oid_tlv.value;
    *oid_length=oid_tlv.value_length;
    *has_parameters=false;
    if(algorithm_cursor.length!=0)
    {
        if(!hx509_cursor_next(&algorithm_cursor,parameters) || (algorithm_cursor.length!=0))
        {
            return false;
        }
        *has_parameters=true;
    }
    return true;
}

static const uint8_t hx509_oid_rsa_md5[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x04};
static const uint8_t hx509_oid_rsa_sha1[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x05};
static const uint8_t hx509_oid_rsa_sha224[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0E};
static const uint8_t hx509_oid_rsa_sha256[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B};
static const uint8_t hx509_oid_rsa_sha384[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0C};
static const uint8_t hx509_oid_rsa_sha512[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0D};
static const uint8_t hx509_oid_rsa_sha512_224[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0F};
static const uint8_t hx509_oid_rsa_sha512_256[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x10};
static const uint8_t hx509_oid_rsa_sha3_224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0D};
static const uint8_t hx509_oid_rsa_sha3_256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0E};
static const uint8_t hx509_oid_rsa_sha3_384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0F};
static const uint8_t hx509_oid_rsa_sha3_512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x10};
static const uint8_t hx509_oid_rsa_sm3[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x78};
static const uint8_t hx509_oid_ecdsa_sha1[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x01};
static const uint8_t hx509_oid_ecdsa_sha224[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x01};
static const uint8_t hx509_oid_ecdsa_sha256[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x02};
static const uint8_t hx509_oid_ecdsa_sha384[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x03};
static const uint8_t hx509_oid_ecdsa_sha512[] = {0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x04};
static const uint8_t hx509_oid_ecdsa_sha3_224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x09};
static const uint8_t hx509_oid_ecdsa_sha3_256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0A};
static const uint8_t hx509_oid_ecdsa_sha3_384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0B};
static const uint8_t hx509_oid_ecdsa_sha3_512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0C};
static const uint8_t hx509_oid_dsa_sha1[] = {0x2A,0x86,0x48,0xCE,0x38,0x04,0x03};
static const uint8_t hx509_oid_dsa_sha224[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x01};
static const uint8_t hx509_oid_dsa_sha256[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x02};
static const uint8_t hx509_oid_dsa_sha384[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x03};
static const uint8_t hx509_oid_dsa_sha512[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x04};
static const uint8_t hx509_oid_rsa_encryption[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
static const uint8_t hx509_oid_rsa_pss[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0A};
static const uint8_t hx509_oid_mgf1[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x08};
static const uint8_t hx509_oid_ed25519[] = {0x2B,0x65,0x70};
static const uint8_t hx509_oid_ed448[] = {0x2B,0x65,0x71};
static const uint8_t hx509_oid_sm2_sm3[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x75};
static const uint8_t hx509_oid_ml_dsa_44[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x11};
static const uint8_t hx509_oid_ml_dsa_65[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x12};
static const uint8_t hx509_oid_ml_dsa_87[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x13};
static const uint8_t hx509_oid_slh_dsa_sha2_128s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x14};
static const uint8_t hx509_oid_slh_dsa_sha2_128f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x15};
static const uint8_t hx509_oid_slh_dsa_sha2_192s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x16};
static const uint8_t hx509_oid_slh_dsa_sha2_192f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x17};
static const uint8_t hx509_oid_slh_dsa_sha2_256s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x18};
static const uint8_t hx509_oid_slh_dsa_sha2_256f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x19};
static const uint8_t hx509_oid_slh_dsa_shake_128s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1A};
static const uint8_t hx509_oid_slh_dsa_shake_128f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1B};
static const uint8_t hx509_oid_slh_dsa_shake_192s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1C};
static const uint8_t hx509_oid_slh_dsa_shake_192f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1D};
static const uint8_t hx509_oid_slh_dsa_shake_256s[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1E};
static const uint8_t hx509_oid_slh_dsa_shake_256f[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x1F};
static const uint8_t hx509_oid_hss_lms[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x10,0x03,0x11};
static const uint8_t hx509_oid_gost2012_256_sign[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x03,0x02};
static const uint8_t hx509_oid_gost2012_512_sign[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x03,0x03};
static const uint8_t hx509_oid_gost2012_256_key[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x01};
static const uint8_t hx509_oid_gost2012_512_key[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x02};

typedef hx509_pss_parameters_t hx509_pss_params_t;

static bool hx509_pss_params_parse(const hasn1_file_pem_slice_t *algorithm,hx509_pss_params_t *params,bool require_parameters);

static hx509_signature_algorithm_t hx509_signature_algorithm_from_oid(const uint8_t *oid,size_t oid_length)
{
#define HX509_OID_CHECK(name,alg) if(hx509_oid_equals(oid,oid_length,name,sizeof(name))) return alg
    HX509_OID_CHECK(hx509_oid_rsa_md5,HX509_SIGNATURE_ALGORITHM_RSA_MD5);
    HX509_OID_CHECK(hx509_oid_rsa_sha1,HX509_SIGNATURE_ALGORITHM_RSA_SHA1);
    HX509_OID_CHECK(hx509_oid_rsa_sha224,HX509_SIGNATURE_ALGORITHM_RSA_SHA224);
    HX509_OID_CHECK(hx509_oid_rsa_sha256,HX509_SIGNATURE_ALGORITHM_RSA_SHA256);
    HX509_OID_CHECK(hx509_oid_rsa_sha384,HX509_SIGNATURE_ALGORITHM_RSA_SHA384);
    HX509_OID_CHECK(hx509_oid_rsa_sha512,HX509_SIGNATURE_ALGORITHM_RSA_SHA512);
    HX509_OID_CHECK(hx509_oid_rsa_sha512_224,HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224);
    HX509_OID_CHECK(hx509_oid_rsa_sha512_256,HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256);
    HX509_OID_CHECK(hx509_oid_rsa_sha3_224,HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224);
    HX509_OID_CHECK(hx509_oid_rsa_sha3_256,HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256);
    HX509_OID_CHECK(hx509_oid_rsa_sha3_384,HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384);
    HX509_OID_CHECK(hx509_oid_rsa_sha3_512,HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512);
    HX509_OID_CHECK(hx509_oid_rsa_sm3,HX509_SIGNATURE_ALGORITHM_RSA_SM3);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha1,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha224,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha256,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha384,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha512,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha3_224,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha3_256,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha3_384,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384);
    HX509_OID_CHECK(hx509_oid_ecdsa_sha3_512,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512);
    HX509_OID_CHECK(hx509_oid_dsa_sha1,HX509_SIGNATURE_ALGORITHM_DSA_SHA1);
    HX509_OID_CHECK(hx509_oid_dsa_sha224,HX509_SIGNATURE_ALGORITHM_DSA_SHA224);
    HX509_OID_CHECK(hx509_oid_dsa_sha256,HX509_SIGNATURE_ALGORITHM_DSA_SHA256);
    HX509_OID_CHECK(hx509_oid_dsa_sha384,HX509_SIGNATURE_ALGORITHM_DSA_SHA384);
    HX509_OID_CHECK(hx509_oid_dsa_sha512,HX509_SIGNATURE_ALGORITHM_DSA_SHA512);
    HX509_OID_CHECK(hx509_oid_rsa_pss,HX509_SIGNATURE_ALGORITHM_RSA_PSS);
    HX509_OID_CHECK(hx509_oid_ed25519,HX509_SIGNATURE_ALGORITHM_ED25519);
    HX509_OID_CHECK(hx509_oid_ed448,HX509_SIGNATURE_ALGORITHM_ED448);
    HX509_OID_CHECK(hx509_oid_sm2_sm3,HX509_SIGNATURE_ALGORITHM_SM2_SM3);
    HX509_OID_CHECK(hx509_oid_ml_dsa_44,HX509_SIGNATURE_ALGORITHM_ML_DSA_44);
    HX509_OID_CHECK(hx509_oid_ml_dsa_65,HX509_SIGNATURE_ALGORITHM_ML_DSA_65);
    HX509_OID_CHECK(hx509_oid_ml_dsa_87,HX509_SIGNATURE_ALGORITHM_ML_DSA_87);
    HX509_OID_CHECK(hx509_oid_slh_dsa_sha2_128s,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S);
    HX509_OID_CHECK(hx509_oid_slh_dsa_sha2_128f,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F);
    HX509_OID_CHECK(hx509_oid_slh_dsa_sha2_192s,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S);
    HX509_OID_CHECK(hx509_oid_slh_dsa_sha2_192f,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F);
    HX509_OID_CHECK(hx509_oid_slh_dsa_sha2_256s,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S);
    HX509_OID_CHECK(hx509_oid_slh_dsa_sha2_256f,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F);
    HX509_OID_CHECK(hx509_oid_slh_dsa_shake_128s,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S);
    HX509_OID_CHECK(hx509_oid_slh_dsa_shake_128f,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F);
    HX509_OID_CHECK(hx509_oid_slh_dsa_shake_192s,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S);
    HX509_OID_CHECK(hx509_oid_slh_dsa_shake_192f,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F);
    HX509_OID_CHECK(hx509_oid_slh_dsa_shake_256s,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S);
    HX509_OID_CHECK(hx509_oid_slh_dsa_shake_256f,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F);
    HX509_OID_CHECK(hx509_oid_hss_lms,HX509_SIGNATURE_ALGORITHM_HSS_LMS);
    HX509_OID_CHECK(hx509_oid_gost2012_256_sign,HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256);
    HX509_OID_CHECK(hx509_oid_gost2012_512_sign,HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512);
#undef HX509_OID_CHECK
    return HX509_SIGNATURE_ALGORITHM_UNKNOWN;
}

static hx509_digest_algorithm_t hx509_signature_digest_from_algorithm(hx509_signature_algorithm_t algorithm)
{
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5:
        return HX509_DIGEST_ALGORITHM_MD5;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1:
        return HX509_DIGEST_ALGORITHM_SHA1;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224:
        return HX509_DIGEST_ALGORITHM_SHA224;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256:
        return HX509_DIGEST_ALGORITHM_SHA256;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384:
        return HX509_DIGEST_ALGORITHM_SHA384;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512:
        return HX509_DIGEST_ALGORITHM_SHA512;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224:
        return HX509_DIGEST_ALGORITHM_SHA512_224;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256:
        return HX509_DIGEST_ALGORITHM_SHA512_256;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224:
        return HX509_DIGEST_ALGORITHM_SHA3_224;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
        return HX509_DIGEST_ALGORITHM_SHA3_256;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
        return HX509_DIGEST_ALGORITHM_SHA3_384;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
        return HX509_DIGEST_ALGORITHM_SHA3_512;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1:
        return HX509_DIGEST_ALGORITHM_SHA1;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224:
        return HX509_DIGEST_ALGORITHM_SHA224;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256:
        return HX509_DIGEST_ALGORITHM_SHA256;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384:
        return HX509_DIGEST_ALGORITHM_SHA384;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512:
        return HX509_DIGEST_ALGORITHM_SHA512;
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3:
    case HX509_SIGNATURE_ALGORITHM_SM2_SM3:
        return HX509_DIGEST_ALGORITHM_SM3;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256:
        return HX509_DIGEST_ALGORITHM_STREEBOG_256;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:
        return HX509_DIGEST_ALGORITHM_STREEBOG_512;
    default:
        break;
    }
    return HX509_DIGEST_ALGORITHM_NONE;
}

static bool hx509_digest_compute(hx509_digest_algorithm_t digest,const uint8_t *data,size_t length,uint8_t *output,size_t *output_length)
{
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_MD5:
    {
        hmd5_md5_t value;
        if(hmd5_md5(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA1:
    {
        hsha1_sha_t value;
        if(hsha1_sha(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA224:
    {
        hsha2_sha224_t value;
        if(hsha2_sha224(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA256:
    {
        hsha2_sha256_t value;
        if(hsha2_sha256(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA384:
    {
        hsha2_sha384_t value;
        if(hsha2_sha384(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA512:
    {
        hsha2_sha512_t value;
        if(hsha2_sha512(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA512_224:
    {
        hsha2_sha512_224_t value;
        if(hsha2_sha512_224(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA512_256:
    {
        hsha2_sha512_256_t value;
        if(hsha2_sha512_256(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA3_224:
    {
        hsha3_sha224_t value;
        if(hsha3_sha224(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA3_256:
    {
        hsha3_sha256_t value;
        if(hsha3_sha256(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA3_384:
    {
        hsha3_sha384_t value;
        if(hsha3_sha384(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SHA3_512:
    {
        hsha3_sha512_t value;
        if(hsha3_sha512(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_SM3:
    {
        hsm3_sm3_t value;
        if(hsm3_sm3(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_STREEBOG_256:
    {
        hstreebog256_hash_t value;
        if(hstreebog256(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    case HX509_DIGEST_ALGORITHM_STREEBOG_512:
    {
        hstreebog512_hash_t value;
        if(hstreebog512(data,length,value)!=0) return false;
        memcpy(output,value,sizeof(value));
        *output_length=sizeof(value);
        return true;
    }
    default:
        break;
    }
    return false;
}

static bool hx509_digest_oid_get(hx509_digest_algorithm_t digest,uint8_t *oid,size_t *oid_length)
{
#define HX509_DIGEST_OID_SET(...) do { static const uint8_t hx509_digest_oid_data[]={__VA_ARGS__}; memcpy(oid,hx509_digest_oid_data,sizeof(hx509_digest_oid_data)); *oid_length=sizeof(hx509_digest_oid_data); return true; } while(0)
    switch(digest)
    {
    case HX509_DIGEST_ALGORITHM_MD5:
        HX509_DIGEST_OID_SET(0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x05);
    case HX509_DIGEST_ALGORITHM_SHA1:
        HX509_DIGEST_OID_SET(0x2B,0x0E,0x03,0x02,0x1A);
    case HX509_DIGEST_ALGORITHM_SHA224:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x04);
    case HX509_DIGEST_ALGORITHM_SHA256:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01);
    case HX509_DIGEST_ALGORITHM_SHA384:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x02);
    case HX509_DIGEST_ALGORITHM_SHA512:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03);
    case HX509_DIGEST_ALGORITHM_SHA512_224:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x05);
    case HX509_DIGEST_ALGORITHM_SHA512_256:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x06);
    case HX509_DIGEST_ALGORITHM_SHA3_224:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x07);
    case HX509_DIGEST_ALGORITHM_SHA3_256:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x08);
    case HX509_DIGEST_ALGORITHM_SHA3_384:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x09);
    case HX509_DIGEST_ALGORITHM_SHA3_512:
        HX509_DIGEST_OID_SET(0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0A);
    case HX509_DIGEST_ALGORITHM_SM3:
        HX509_DIGEST_OID_SET(0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x11);
    case HX509_DIGEST_ALGORITHM_STREEBOG_256:
        HX509_DIGEST_OID_SET(0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x02);
    case HX509_DIGEST_ALGORITHM_STREEBOG_512:
        HX509_DIGEST_OID_SET(0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x03);
    default:
        break;
    }
#undef HX509_DIGEST_OID_SET
    return false;
}

static bool hx509_get_certificate_algorithm(const uint8_t *cert_der,size_t cert_length,uint8_t *oid,size_t *oid_length)
{
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL))
    {
        return false;
    }
    if(object.type != HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE)
    {
        return false;
    }
    const uint8_t *algorithm_oid=NULL;
    size_t algorithm_oid_length=0;
    hx509_tlv_t parameters;
    bool has_parameters=false;
    if(!hx509_algorithm_identifier_parse(&object.data.certificate.signature_algorithm,&algorithm_oid,&algorithm_oid_length,&parameters,&has_parameters))
    {
        return false;
    }
    if(algorithm_oid_length > *oid_length)
    {
        return false;
    }
    memcpy(oid,algorithm_oid,algorithm_oid_length);
    *oid_length=algorithm_oid_length;
    return true;
}

hx509_signature_algorithm_t hx509_signature_algorithm_get(const uint8_t *cert_der,size_t cert_length)
{
    uint8_t oid[16];
    size_t oid_length=sizeof(oid);
    if(!hx509_get_certificate_algorithm(cert_der,cert_length,oid,&oid_length))
    {
        return HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    }
    return hx509_signature_algorithm_from_oid(oid,oid_length);
}

hx509_digest_algorithm_t hx509_signature_digest_get(const uint8_t *cert_der,size_t cert_length)
{
    hx509_signature_algorithm_t algorithm=hx509_signature_algorithm_get(cert_der,cert_length);
    if(algorithm==HX509_SIGNATURE_ALGORITHM_RSA_PSS)
    {
        hasn1_file_pem_object_t object;
        if(hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&object,NULL,NULL)
                && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
        {
            hx509_pss_params_t params;
            if(hx509_pss_params_parse(&object.data.certificate.signature_algorithm,&params,true))
            {
                return params.hash;
            }
        }
        return HX509_DIGEST_ALGORITHM_NONE;
    }
    return hx509_signature_digest_from_algorithm(algorithm);
}

static bool hx509_integer_slice(const hasn1_file_pem_slice_t *slice,const uint8_t **value,size_t *value_length)
{
    hasn1_file_pem_slice_t raw;
    if((slice==NULL) || (value==NULL) || (value_length==NULL) || !hasn1_file_pem_slice_value(slice,&raw))
    {
        return false;
    }
    if((raw.length==0) || ((raw.data[0]&0x80)!=0))
    {
        return false;
    }
    if((raw.length>1) && (raw.data[0]==0) && ((raw.data[1]&0x80)==0))
    {
        return false;
    }
    size_t offset=0;
    while((offset < raw.length) && (raw.data[offset] == 0))
    {
        offset++;
    }
    size_t length=raw.length-offset;
    if((offset>1) || (length == 0))
    {
        return false;
    }
    *value=&raw.data[offset];
    *value_length=length;
    return true;
}

static bool hx509_rsa_verify(hx509_digest_algorithm_t digest,const uint8_t *hash,size_t hash_length,const uint8_t *signature,size_t signature_length,const uint8_t *modulus,size_t modulus_length,const uint8_t *exponent,size_t exponent_length)
{
    uint8_t digest_oid[16]= {0};
    size_t digest_oid_length=0;
    if(!hx509_digest_oid_get(digest,digest_oid,&digest_oid_length))
    {
        return false;
    }
    if((modulus==NULL) || (modulus_length==0) || (exponent==NULL) || (exponent_length==0) || (signature==NULL))
    {
        return false;
    }
    size_t modulus_offset=0;
    while((modulus_offset<modulus_length) && (modulus[modulus_offset]==0))
    {
        modulus_offset++;
    }
    size_t normalized_modulus_length=modulus_length-modulus_offset;
    size_t exponent_offset=0;
    while((exponent_offset<exponent_length) && (exponent[exponent_offset]==0))
    {
        exponent_offset++;
    }
    size_t normalized_exponent_length=exponent_length-exponent_offset;
    if((normalized_modulus_length==0) || (normalized_exponent_length==0)
            || (normalized_modulus_length>(SIZE_MAX/8))
            || (normalized_exponent_length>normalized_modulus_length))
    {
        return false;
    }
    if(!hpss_rsa_modulus_policy_check(&modulus[modulus_offset],normalized_modulus_length,NULL,NULL)
            || !hpss_rsa_public_exponent_policy_check(&exponent[exponent_offset],normalized_exponent_length,normalized_modulus_length))
    {
        return false;
    }
    size_t bits=normalized_modulus_length*8;
    size_t key_bytes=hrsa_key_bytes(bits);
    if((key_bytes==0) || (key_bytes!=normalized_modulus_length))
    {
        return false;
    }
    if((signature_length==0) || (signature_length>key_bytes))
    {
        return false;
    }
    size_t public_size=hrsa_public_key_size(bits);
    size_t context_size=hrsa_context_size(bits);
    if((public_size==0) || (context_size==0))
    {
        return false;
    }
    uint8_t *cipher=(uint8_t *)hmalloc(key_bytes);
    uint8_t *data_block=(uint8_t *)hmalloc(key_bytes);
    void *public_buffer=hmalloc(public_size);
    void *context_buffer=hmalloc(context_size);
    bool ret=false;
    if((cipher!=NULL) && (data_block!=NULL) && (public_buffer!=NULL) && (context_buffer!=NULL))
    {
        memset(cipher,0,key_bytes);
        memcpy(&cipher[key_bytes-signature_length],signature,signature_length);
        hrsa_public_key_t *key=hrsa_public_key_init(public_buffer,public_size,bits);
        hrsa_context_t *ctx=hrsa_context_init(context_buffer,context_size,bits);
        bool op_ok=false;
        if((key!=NULL) && (ctx!=NULL))
        {
            hrsa_public_key_load_n(key,&modulus[modulus_offset],normalized_modulus_length);
            hrsa_public_key_load_e(key,&exponent[exponent_offset],normalized_exponent_length);
            op_ok=hrsa_decipher(ctx,data_block,cipher,key);
        }
        if(op_ok)
        {
            const uint8_t *digest_info=NULL;
            size_t digest_info_length=0;
            if(!hpkcs1_check_padding_ex(data_block,key_bytes,&digest_info,&digest_info_length,HPKCS1_BT_TYPE_1,true))
            {
                goto hx509_rsa_verify_exit;
            }
            hx509_cursor_t cursor={digest_info,digest_info_length};
            hx509_tlv_t sequence,algorithm,algorithm_oid,octet;
            if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence))
            {
                goto hx509_rsa_verify_exit;
            }
            hx509_cursor_t sequence_cursor={sequence.value,sequence.value_length};
            if(!hx509_cursor_next(&sequence_cursor,&algorithm) || !hx509_tlv_is_sequence(&algorithm))
            {
                goto hx509_rsa_verify_exit;
            }
            hx509_cursor_t algorithm_cursor={algorithm.value,algorithm.value_length};
            if(!hx509_cursor_next(&algorithm_cursor,&algorithm_oid) || !hx509_tlv_oid_equals(&algorithm_oid,digest_oid,digest_oid_length))
            {
                goto hx509_rsa_verify_exit;
            }
            if(algorithm_cursor.length != 0)
            {
                hx509_tlv_t parameters;
                if(!hx509_cursor_next(&algorithm_cursor,&parameters)
                        || !hx509_tlv_is_null(&parameters)
                        || (parameters.value_length != 0)
                        || (algorithm_cursor.length != 0))
                {
                    goto hx509_rsa_verify_exit;
                }
            }
            if(!hx509_cursor_next(&sequence_cursor,&octet) || !hx509_tlv_is_octet_string(&octet))
            {
                goto hx509_rsa_verify_exit;
            }
            if((cursor.length != 0) || (sequence_cursor.length != 0))
            {
                goto hx509_rsa_verify_exit;
            }
            ret=(octet.value_length == hash_length) && (hconstant_time_memcmp(octet.value,hash,hash_length)==0);
        }
    }
hx509_rsa_verify_exit:
    if(cipher!=NULL)
    {
        hsecure_zero(cipher,key_bytes);
        hfree(cipher);
    }
    if(data_block!=NULL)
    {
        hsecure_zero(data_block,key_bytes);
        hfree(data_block);
    }
    if(public_buffer!=NULL)
    {
        hsecure_zero(public_buffer,public_size);
        hfree(public_buffer);
    }
    if(context_buffer!=NULL)
    {
        hsecure_zero(context_buffer,context_size);
        hfree(context_buffer);
    }
    return ret;
}



static const uint8_t hx509_oid_c2pnb163v1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x01};
static const uint8_t hx509_oid_c2pnb163v2[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x02};
static const uint8_t hx509_oid_c2pnb163v3[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x03};
static const uint8_t hx509_oid_c2pnb176v1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x04};
static const uint8_t hx509_oid_c2tnb191v1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x05};
static const uint8_t hx509_oid_c2tnb191v2[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x06};
static const uint8_t hx509_oid_c2tnb191v3[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x07};
static const uint8_t hx509_oid_c2pnb208w1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0A};
static const uint8_t hx509_oid_c2tnb239v1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0B};
static const uint8_t hx509_oid_c2tnb239v2[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0C};
static const uint8_t hx509_oid_c2tnb239v3[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x0D};
static const uint8_t hx509_oid_c2pnb272w1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x10};
static const uint8_t hx509_oid_c2pnb304w1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x11};
static const uint8_t hx509_oid_c2tnb359v1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x12};
static const uint8_t hx509_oid_c2pnb368w1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x13};
static const uint8_t hx509_oid_c2tnb431r1[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x00,0x14};

typedef struct
{
    hx509_ec_curve_t curve;
    const uint8_t *oid;
    size_t oid_length;
    const hecdsa_bin_curve_t *bin_curve;
} hx509_bin_curve_info_t;

static const hx509_bin_curve_info_t hx509_bin_curves[]=
{
    {HX509_EC_CURVE_C2PNB163V1,hx509_oid_c2pnb163v1,sizeof(hx509_oid_c2pnb163v1),&hecdsa_bin_curve_c2pnb163v1},
    {HX509_EC_CURVE_C2PNB163V2,hx509_oid_c2pnb163v2,sizeof(hx509_oid_c2pnb163v2),&hecdsa_bin_curve_c2pnb163v2},
    {HX509_EC_CURVE_C2PNB163V3,hx509_oid_c2pnb163v3,sizeof(hx509_oid_c2pnb163v3),&hecdsa_bin_curve_c2pnb163v3},
    {HX509_EC_CURVE_C2PNB176V1,hx509_oid_c2pnb176v1,sizeof(hx509_oid_c2pnb176v1),&hecdsa_bin_curve_c2pnb176v1},
    {HX509_EC_CURVE_C2TNB191V1,hx509_oid_c2tnb191v1,sizeof(hx509_oid_c2tnb191v1),&hecdsa_bin_curve_c2tnb191v1},
    {HX509_EC_CURVE_C2TNB191V2,hx509_oid_c2tnb191v2,sizeof(hx509_oid_c2tnb191v2),&hecdsa_bin_curve_c2tnb191v2},
    {HX509_EC_CURVE_C2TNB191V3,hx509_oid_c2tnb191v3,sizeof(hx509_oid_c2tnb191v3),&hecdsa_bin_curve_c2tnb191v3},
    {HX509_EC_CURVE_C2PNB208W1,hx509_oid_c2pnb208w1,sizeof(hx509_oid_c2pnb208w1),&hecdsa_bin_curve_c2pnb208w1},
    {HX509_EC_CURVE_C2TNB239V1,hx509_oid_c2tnb239v1,sizeof(hx509_oid_c2tnb239v1),&hecdsa_bin_curve_c2tnb239v1},
    {HX509_EC_CURVE_C2TNB239V2,hx509_oid_c2tnb239v2,sizeof(hx509_oid_c2tnb239v2),&hecdsa_bin_curve_c2tnb239v2},
    {HX509_EC_CURVE_C2TNB239V3,hx509_oid_c2tnb239v3,sizeof(hx509_oid_c2tnb239v3),&hecdsa_bin_curve_c2tnb239v3},
    {HX509_EC_CURVE_C2PNB272W1,hx509_oid_c2pnb272w1,sizeof(hx509_oid_c2pnb272w1),&hecdsa_bin_curve_c2pnb272w1},
    {HX509_EC_CURVE_C2PNB304W1,hx509_oid_c2pnb304w1,sizeof(hx509_oid_c2pnb304w1),&hecdsa_bin_curve_c2pnb304w1},
    {HX509_EC_CURVE_C2TNB359V1,hx509_oid_c2tnb359v1,sizeof(hx509_oid_c2tnb359v1),&hecdsa_bin_curve_c2tnb359v1},
    {HX509_EC_CURVE_C2PNB368W1,hx509_oid_c2pnb368w1,sizeof(hx509_oid_c2pnb368w1),&hecdsa_bin_curve_c2pnb368w1},
    {HX509_EC_CURVE_C2TNB431R1,hx509_oid_c2tnb431r1,sizeof(hx509_oid_c2tnb431r1),&hecdsa_bin_curve_c2tnb431r1}
};

static const hx509_bin_curve_info_t *hx509_bin_curve_get(hx509_ec_curve_t curve)
{
    for(size_t i=0; i<sizeof(hx509_bin_curves)/sizeof(hx509_bin_curves[0]); i++)
    {
        if(hx509_bin_curves[i].curve==curve)
        {
            return &hx509_bin_curves[i];
        }
    }
    return NULL;
}

static hx509_ec_curve_t hx509_ec_curve_get(const hasn1_file_pem_slice_t *algorithm)
{
    static const uint8_t p224[]={0x2B,0x81,0x04,0x00,0x21};
    static const uint8_t p256[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    static const uint8_t p384[]={0x2B,0x81,0x04,0x00,0x22};
    static const uint8_t p521[]={0x2B,0x81,0x04,0x00,0x23};
    static const uint8_t k256[]={0x2B,0x81,0x04,0x00,0x0A};
    static const uint8_t bp256[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x07};
    static const uint8_t bp384[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0B};
    static const uint8_t bp512[]={0x2B,0x24,0x03,0x03,0x02,0x08,0x01,0x01,0x0D};
    if((algorithm == NULL) || (algorithm->data == NULL))
    {
        return HX509_EC_CURVE_UNKNOWN;
    }
    hx509_cursor_t cursor={algorithm->data,algorithm->length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence) || (cursor.length!=0))
    {
        return HX509_EC_CURVE_UNKNOWN;
    }
    hx509_cursor_t sequence_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t oid,parameters;
    if(!hx509_cursor_next(&sequence_cursor,&oid) || !hx509_tlv_is_oid(&oid))
    {
        return HX509_EC_CURVE_UNKNOWN;
    }
    if(!hx509_cursor_next(&sequence_cursor,&parameters) || !hx509_tlv_is_oid(&parameters) || (sequence_cursor.length!=0))
    {
        return HX509_EC_CURVE_UNKNOWN;
    }
    if(hx509_tlv_oid_equals(&parameters,p224,sizeof(p224))) return HX509_EC_CURVE_P224;
    if(hx509_tlv_oid_equals(&parameters,p256,sizeof(p256))) return HX509_EC_CURVE_P256;
    if(hx509_tlv_oid_equals(&parameters,p384,sizeof(p384))) return HX509_EC_CURVE_P384;
    if(hx509_tlv_oid_equals(&parameters,p521,sizeof(p521))) return HX509_EC_CURVE_P521;
    if(hx509_tlv_oid_equals(&parameters,k256,sizeof(k256))) return HX509_EC_CURVE_SECP256K1;
    if(hx509_tlv_oid_equals(&parameters,bp256,sizeof(bp256))) return HX509_EC_CURVE_BRAINPOOL_P256R1;
    if(hx509_tlv_oid_equals(&parameters,bp384,sizeof(bp384))) return HX509_EC_CURVE_BRAINPOOL_P384R1;
    if(hx509_tlv_oid_equals(&parameters,bp512,sizeof(bp512))) return HX509_EC_CURVE_BRAINPOOL_P512R1;
    for(size_t i=0; i<sizeof(hx509_bin_curves)/sizeof(hx509_bin_curves[0]); i++)
    {
        if(hx509_tlv_oid_equals(&parameters,hx509_bin_curves[i].oid,hx509_bin_curves[i].oid_length))
        {
            return hx509_bin_curves[i].curve;
        }
    }
    return HX509_EC_CURVE_UNKNOWN;
}

static bool hx509_bit_string_value(const hasn1_file_pem_slice_t *slice,const uint8_t **value,size_t *value_length)
{
    hasn1_file_pem_slice_t raw;
    if(!hasn1_file_pem_slice_value(slice,&raw) || (raw.length < 1) || (raw.data[0] != 0))
    {
        return false;
    }
    *value=raw.data+1;
    *value_length=raw.length-1;
    return true;
}

/*
 * 校验DER INTEGER为规范编码的非负整数:拒绝负数与非最小编码。
 */
static bool hx509_tlv_integer_unsigned(const hx509_tlv_t *tlv)
{
    if(!hx509_tlv_is_integer(tlv) || (tlv->value_length==0))
    {
        return false;
    }
    if((tlv->value[0]&0x80)!=0)
    {
        return false;
    }
    if((tlv->value_length>1) && (tlv->value[0]==0) && ((tlv->value[1]&0x80)==0))
    {
        return false;
    }
    return true;
}

static bool hx509_ecdsa_signature(const hasn1_file_pem_slice_t *signature,uint8_t *r,uint8_t *s,size_t bytes)
{
    const uint8_t *der=NULL;
    size_t der_length=0;
    if(!hx509_bit_string_value(signature,&der,&der_length))
    {
        return false;
    }
    hx509_cursor_t cursor={der,der_length};
    hx509_tlv_t sequence,r_tlv,s_tlv;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hx509_cursor_t sequence_cursor={sequence.value,sequence.value_length};
    if(!hx509_cursor_next(&sequence_cursor,&r_tlv) || !hx509_tlv_integer_unsigned(&r_tlv))
    {
        return false;
    }
    if(!hx509_cursor_next(&sequence_cursor,&s_tlv) || !hx509_tlv_integer_unsigned(&s_tlv) || (sequence_cursor.length!=0))
    {
        return false;
    }
    size_t r_length=0,s_length=0;
    const uint8_t *r_value=r_tlv.value,*s_value=s_tlv.value;
    while((r_length < r_tlv.value_length) && (r_value[0] == 0)) { r_value++; r_length++; }
    r_length=r_tlv.value_length-(r_value-r_tlv.value);
    while((s_length < s_tlv.value_length) && (s_value[0] == 0)) { s_value++; s_length++; }
    s_length=s_tlv.value_length-(s_value-s_tlv.value);
    if((r_length > bytes) || (s_length > bytes))
    {
        return false;
    }
    memset(r,0,bytes);
    memset(s,0,bytes);
    memcpy(&r[bytes-r_length],r_value,r_length);
    memcpy(&s[bytes-s_length],s_value,s_length);
    return true;
}

/*
 * 校验未压缩EC公钥满足曲线方程:解压x得到曲线上的y,并与输入中的y比较。
 */
static bool hx509_ec_uncompressed_point_check(hx509_ec_curve_t curve,const uint8_t *point,size_t point_length,size_t bytes)
{
    if((point==NULL) || (point_length!=(1+2*bytes)) || (point[0]!=0x04))
    {
        return false;
    }
    const hx509_bin_curve_info_t *bin_curve=hx509_bin_curve_get(curve);
    if(bin_curve!=NULL)
    {
        uint8_t compressed[67]= {0};
        uint8_t decompressed[132]= {0};
        bool ok=false;
        memcpy(&compressed[1],&point[1],bytes);
        for(uint8_t prefix=0x02; prefix<=0x03; prefix++)
        {
            compressed[0]=prefix;
            if(hecdsa_bin_public_key_decompress(bin_curve->bin_curve,decompressed,compressed)
                    && (memcmp(&decompressed[bytes],&point[1+bytes],bytes)==0))
            {
                ok=true;
                break;
            }
        }
        hsecure_zero(decompressed,sizeof(decompressed));
        return ok;
    }
    uint8_t compressed[67]= {0};
    uint8_t decompressed[132]= {0};
    compressed[0]=(uint8_t)(0x02|(point[point_length-1]&0x01));
    memcpy(&compressed[1],&point[1],bytes);
    bool ok=false;
    switch(curve)
    {
    case HX509_EC_CURVE_P224:
        ok=hecdsa224_public_key_decompress(&hecdsa224_curve_secp224r1,compressed,decompressed)!=0;
        break;
    case HX509_EC_CURVE_P256:
        ok=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256r1,compressed,decompressed)!=0;
        break;
    case HX509_EC_CURVE_SECP256K1:
        ok=hecdsa256_public_key_decompress(&hecdsa256_curve_secp256k1,compressed,decompressed)!=0;
        break;
    case HX509_EC_CURVE_BRAINPOOL_P256R1:
        ok=hecdsa256_public_key_decompress(&hecdsa256_curve_brainpoolP256r1,compressed,decompressed)!=0;
        break;
    case HX509_EC_CURVE_P384:
        ok=hecdsa384_public_key_decompress(&hecdsa384_curve_secp384r1,compressed,decompressed)!=0;
        break;
    case HX509_EC_CURVE_BRAINPOOL_P384R1:
        ok=hecdsa384_public_key_decompress(&hecdsa384_curve_brainpoolP384r1,compressed,decompressed)!=0;
        break;
    case HX509_EC_CURVE_P521:
        ok=hecdsa521_public_key_decompress(&hecdsa521_curve_secp521r1,compressed,decompressed)!=0;
        break;
    case HX509_EC_CURVE_BRAINPOOL_P512R1:
        ok=hecdsa512_public_key_decompress(&hecdsa512_curve_brainpoolP512r1,compressed,decompressed)!=0;
        break;
    default:
        break;
    }
    bool check_ok=ok && (memcmp(&decompressed[bytes],&point[1+bytes],bytes)==0);
    hsecure_zero(decompressed,sizeof(decompressed));
    return check_ok;
}

static bool hx509_ecdsa_verify(hx509_signature_algorithm_t algorithm,hx509_digest_algorithm_t digest,const uint8_t *hash,size_t hash_length,const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key)
{
    (void)algorithm;
    (void)digest;
    hx509_ec_curve_t curve=hx509_ec_curve_get(&key->data.pkey.algorithm);
    if(curve == HX509_EC_CURVE_UNKNOWN)
    {
        return false;
    }
    const hx509_bin_curve_info_t *bin_curve=hx509_bin_curve_get(curve);
    if(bin_curve!=NULL)
    {
        size_t bytes=bin_curve->bin_curve->bytes;
        const uint8_t *point=NULL;
        size_t point_length=0;
        if(!hx509_bit_string_value(&key->data.pkey.public_key,&point,&point_length))
        {
            return false;
        }
        uint8_t public_key[67]= {0};
        if((point_length==bytes+1) && ((point[0]==0x02) || (point[0]==0x03)))
        {
            memcpy(public_key,point,bytes+1);
        }
        else if((point_length==1+2*bytes) && (point[0]==0x04))
        {
            if(!hx509_ec_uncompressed_point_check(curve,point,point_length,bytes))
            {
                return false;
            }
            uint8_t decompressed[132]= {0};
            bool found=false;
            for(uint8_t prefix=0x02; prefix<=0x03; prefix++)
            {
                public_key[0]=prefix;
                memcpy(&public_key[1],&point[1],bytes);
                if(hecdsa_bin_public_key_decompress(bin_curve->bin_curve,decompressed,public_key)
                        && (memcmp(&decompressed[bytes],&point[1+bytes],bytes)==0))
                {
                    found=true;
                    break;
                }
            }
            hsecure_zero(decompressed,sizeof(decompressed));
            if(!found)
            {
                return false;
            }
        }
        else
        {
            return false;
        }
        uint8_t r[66]= {0},s[66]= {0};
        if(!hx509_ecdsa_signature(signature,r,s,bytes))
        {
            return false;
        }
        uint8_t sig[132]= {0};
        memcpy(sig,r,bytes);
        memcpy(&sig[bytes],s,bytes);
        return hecdsa_bin_verify(bin_curve->bin_curve,public_key,hash,hash_length,sig);
    }
    size_t bytes=0;
    switch(curve)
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
    const uint8_t *point=NULL;
    size_t point_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&point,&point_length))
    {
        return false;
    }
    uint8_t public_key[67]= {0};
    if((point_length == bytes+1) && ((point[0] == 0x02) || (point[0] == 0x03)))
    {
        memcpy(public_key,point,bytes+1);
    }
    else if((point_length == 1+2*bytes) && (point[0] == 0x04))
    {
        if(!hx509_ec_uncompressed_point_check(curve,point,point_length,bytes))
        {
            return false;
        }
        public_key[0]=(uint8_t)(0x02 | (point[point_length-1] & 0x01));
        memcpy(&public_key[1],&point[1],bytes);
    }
    else
    {
        return false;
    }
    uint8_t r[66]= {0},s[66]= {0},hash_buf[66]= {0};
    if(!hx509_ecdsa_signature(signature,r,s,bytes))
    {
        return false;
    }
    if(hash_length >= bytes)
    {
        memcpy(hash_buf,hash,bytes);
    }
    else
    {
        memcpy(&hash_buf[bytes-hash_length],hash,hash_length);
    }
    uint8_t sig[132]= {0};
    memcpy(sig,r,bytes);
    memcpy(&sig[bytes],s,bytes);
    switch(curve)
    {
    case HX509_EC_CURVE_P224:
        return hecdsa224_verify(&hecdsa224_curve_secp224r1,public_key,hash_buf,sig)!=0;
    case HX509_EC_CURVE_P256:
        return hecdsa256_verify(&hecdsa256_curve_secp256r1,public_key,hash_buf,sig)!=0;
    case HX509_EC_CURVE_P384:
        return hecdsa384_verify(&hecdsa384_curve_secp384r1,public_key,hash_buf,sig)!=0;
    case HX509_EC_CURVE_P521:
        return hecdsa521_verify(&hecdsa521_curve_secp521r1,public_key,hash_buf,sig)!=0;
    case HX509_EC_CURVE_SECP256K1:
        return hecdsa256_verify(&hecdsa256_curve_secp256k1,public_key,hash_buf,sig)!=0;
    case HX509_EC_CURVE_BRAINPOOL_P256R1:
        return hecdsa256_verify(&hecdsa256_curve_brainpoolP256r1,public_key,hash_buf,sig)!=0;
    case HX509_EC_CURVE_BRAINPOOL_P384R1:
        return hecdsa384_verify(&hecdsa384_curve_brainpoolP384r1,public_key,hash_buf,sig)!=0;
    case HX509_EC_CURVE_BRAINPOOL_P512R1:
        return hecdsa512_verify(&hecdsa512_curve_brainpoolP512r1,public_key,hash_buf,sig)!=0;
    default:
        break;
    }
    return false;
}

static bool hx509_sm2_verify(const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key,const uint8_t *message,size_t message_length)
{
    const uint8_t *point=NULL;
    size_t point_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&point,&point_length)
            || (point_length != HSM2_PUBLIC_KEY_SIZE) || (point[0] != 0x04))
    {
        return false;
    }
    uint8_t r[32]= {0},s[32]= {0};
    if(!hx509_ecdsa_signature(signature,r,s,sizeof(r)))
    {
        return false;
    }
    uint8_t raw_signature[HSM2_SIGNATURE_SIZE]= {0};
    memcpy(raw_signature,r,sizeof(r));
    memcpy(&raw_signature[sizeof(r)],s,sizeof(s));
    if(hsm2_verify(&hsm2_curve_sm2,point,NULL,0,message,message_length,raw_signature)!=0)
    {
        return true;
    }
    /*
     * 部分实现使用空用户ID,此处兼容这种情况。
     */
    return hsm2_verify(&hsm2_curve_sm2,point,(const uint8_t *)"",0,message,message_length,raw_signature)!=0;
}

static bool hx509_ed25519_verify(const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key,const uint8_t *message,size_t message_length)
{
    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    const uint8_t *signature_value=NULL;
    size_t signature_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&public_key,&public_key_length)
            || (public_key_length != HED25519_EDSIGN_PUBLIC_KEY_SIZE))
    {
        return false;
    }
    if(!hx509_bit_string_value(signature,&signature_value,&signature_length)
            || (signature_length != HED25519_EDSIGN_SIGNATURE_SIZE))
    {
        return false;
    }
    hed25519_edsign_verify_state_t state;
    hed25519_edsign_verify_init(&state,NULL,signature_value,public_key);
    hed25519_edsign_verify_add(&state,message,(int)message_length);
    return hed25519_edsign_verify(&state,signature_value,public_key);
}

static bool hx509_ed448_verify(const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key,const uint8_t *message,size_t message_length)
{
    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    const uint8_t *signature_value=NULL;
    size_t signature_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&public_key,&public_key_length)
            || (public_key_length != HED448_PUBLIC_KEY_SIZE))
    {
        return false;
    }
    if(!hx509_bit_string_value(signature,&signature_value,&signature_length)
            || (signature_length != HED448_SIGNATURE_SIZE))
    {
        return false;
    }
    hed448_context_t ctx;
    memset(&ctx,0,sizeof(ctx));
    return hed448_verify(&ctx,signature_value,public_key,message,message_length);
}

typedef struct
{
    const uint8_t *oid;
    size_t oid_length;
    size_t public_key_length;
    size_t signature_length;
} hx509_pq_algorithm_t;

static bool hx509_signature_algorithm_is_pq(hx509_signature_algorithm_t algorithm)
{
    return (algorithm>=HX509_SIGNATURE_ALGORITHM_ML_DSA_44) && (algorithm<=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F);
}

static bool hx509_pq_algorithm_get(hx509_signature_algorithm_t algorithm,hx509_pq_algorithm_t *params)
{
#define HX509_PQ_ALGORITHM_SET(oid_value,public_key_size,signature_size) \
    do { \
        params->oid=oid_value; \
        params->oid_length=sizeof(oid_value); \
        params->public_key_length=(public_key_size); \
        params->signature_length=(signature_size); \
        return true; \
    } while(0)
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
        HX509_PQ_ALGORITHM_SET(hx509_oid_ml_dsa_44,HMLDSA44_PUBLIC_KEY_BYTES,HMLDSA44_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
        HX509_PQ_ALGORITHM_SET(hx509_oid_ml_dsa_65,HMLDSA65_PUBLIC_KEY_BYTES,HMLDSA65_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        HX509_PQ_ALGORITHM_SET(hx509_oid_ml_dsa_87,HMLDSA87_PUBLIC_KEY_BYTES,HMLDSA87_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_sha2_128s,HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128S_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_sha2_128f,HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128F_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_sha2_192s,HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_192S_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_sha2_192f,HSLHDSA_SHA2_192F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_192F_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_sha2_256s,HSLHDSA_SHA2_256S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_256S_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_sha2_256f,HSLHDSA_SHA2_256F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_256F_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_shake_128s,HSLHDSA_SHAKE_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128S_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_shake_128f,HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128F_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_shake_192s,HSLHDSA_SHAKE_192S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_192S_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_shake_192f,HSLHDSA_SHAKE_192F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_192F_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_shake_256s,HSLHDSA_SHAKE_256S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_256S_SIGNATURE_BYTES);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        HX509_PQ_ALGORITHM_SET(hx509_oid_slh_dsa_shake_256f,HSLHDSA_SHAKE_256F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_256F_SIGNATURE_BYTES);
    default:
        break;
    }
#undef HX509_PQ_ALGORITHM_SET
    return false;
}

static bool hx509_algorithm_identifier_oid_get(const hasn1_file_pem_slice_t *algorithm,const uint8_t **oid,size_t *oid_length)
{
    hx509_tlv_t parameters;
    bool has_parameters=false;
    return hx509_algorithm_identifier_parse(algorithm,oid,oid_length,&parameters,&has_parameters);
}

static bool hx509_algorithm_identifier_parameters_absent(const hasn1_file_pem_slice_t *algorithm)
{
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    hx509_tlv_t parameters;
    bool has_parameters=false;
    return hx509_algorithm_identifier_parse(algorithm,&oid,&oid_length,&parameters,&has_parameters) && (!has_parameters);
}

static uint32_t hx509_hss_load_u32(const uint8_t *data)
{
    return ((uint32_t)data[0]<<24)|((uint32_t)data[1]<<16)|((uint32_t)data[2]<<8)|(uint32_t)data[3];
}

static bool hx509_hss_lms_public_key_size(const uint8_t *public_key,size_t public_key_length,size_t *size)
{
    if((public_key==NULL) || (size==NULL) || (public_key_length<24))
    {
        return false;
    }
    hlms_params_t params;
    if(!hlms_params_init(&params,hx509_hss_load_u32(public_key),hx509_hss_load_u32(public_key+4)))
    {
        return false;
    }
    size_t length=hlms_public_key_size(&params);
    if((length<24) || (length!=public_key_length))
    {
        return false;
    }
    *size=length;
    return true;
}

/*
 * 将RFC 8708/OpenSSL的HSS公钥规范化为hhss_verify所需的编码。
 * 支持 u32层数||LMS公钥 以及省略层数的LMS公钥(按单层处理)。
 */
static bool hx509_hss_public_key_normalize(const uint8_t *public_key,size_t public_key_length,uint8_t *normalized,size_t normalized_capacity,size_t *normalized_length)
{
    if((public_key==NULL) || (normalized==NULL) || (normalized_length==NULL))
    {
        return false;
    }
    size_t lms_length=0;
    /*
     * RFC 8708与OpenSSL使用 u32(L)||lms_public_key。
     */
    if(public_key_length>4)
    {
        uint32_t levels=hx509_hss_load_u32(public_key);
        if((levels>=1) && (levels<=HLMS_MAX_LEVELS)
                && hx509_hss_lms_public_key_size(public_key+4,public_key_length-4,&lms_length))
        {
            if(public_key_length>normalized_capacity)
            {
                return false;
            }
            memcpy(normalized,public_key,public_key_length);
            *normalized_length=public_key_length;
            return true;
        }
    }
    /*
     * 兼容仅编码LMS公钥的实现,按单层HSS处理。
     */
    if(hx509_hss_lms_public_key_size(public_key,public_key_length,&lms_length))
    {
        if((lms_length+4)>normalized_capacity)
        {
            return false;
        }
        normalized[0]=0;
        normalized[1]=0;
        normalized[2]=0;
        normalized[3]=1;
        memcpy(normalized+4,public_key,lms_length);
        *normalized_length=lms_length+4;
        return true;
    }
    return false;
}

static bool hx509_hss_signature_verify(const hasn1_file_pem_slice_t *signature_algorithm,const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key,const uint8_t *message,size_t message_length)
{
    if((signature_algorithm==NULL) || (signature==NULL) || (key==NULL))
    {
        return false;
    }
    /*
     * 公钥与签名算法必须均为id-alg-hss-lms-hashsig,且参数必须缺省。
     */
    const uint8_t *key_oid=NULL;
    size_t key_oid_length=0;
    if(!hx509_algorithm_identifier_oid_get(&key->data.pkey.algorithm,&key_oid,&key_oid_length)
            || !hx509_oid_equals(key_oid,key_oid_length,hx509_oid_hss_lms,sizeof(hx509_oid_hss_lms))
            || !hx509_algorithm_identifier_parameters_absent(&key->data.pkey.algorithm))
    {
        return false;
    }
    const uint8_t *signature_oid=NULL;
    size_t signature_oid_length=0;
    if(!hx509_algorithm_identifier_oid_get(signature_algorithm,&signature_oid,&signature_oid_length)
            || !hx509_oid_equals(signature_oid,signature_oid_length,hx509_oid_hss_lms,sizeof(hx509_oid_hss_lms))
            || !hx509_algorithm_identifier_parameters_absent(signature_algorithm))
    {
        return false;
    }
    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&public_key,&public_key_length))
    {
        return false;
    }
    uint8_t normalized[4+HLMS_MAX_HASH_BYTES+24];
    size_t normalized_length=0;
    if(!hx509_hss_public_key_normalize(public_key,public_key_length,normalized,sizeof(normalized),&normalized_length))
    {
        return false;
    }
    const uint8_t *signature_value=NULL;
    size_t signature_value_length=0;
    if(!hx509_bit_string_value(signature,&signature_value,&signature_value_length) || (signature_value_length<4))
    {
        return false;
    }
    /*
     * RFC 8708的HSS签名包含u32(Nspk)前缀。
     */
    if(hhss_verify(signature_value,signature_value_length,message,message_length,normalized,normalized_length))
    {
        return true;
    }
    /*
     * OpenSSL当前实现只支持单层树并使用不含u32(Nspk)前缀的LMS签名,此处兼容该编码。
     */
    if((hx509_hss_load_u32(normalized)==1) && (signature_value_length<=65536))
    {
        size_t hss_signature_length=4+signature_value_length;
        uint8_t *hss_signature=(uint8_t *)hmalloc(hss_signature_length);
        if(hss_signature==NULL)
        {
            return false;
        }
        hss_signature[0]=0;
        hss_signature[1]=0;
        hss_signature[2]=0;
        hss_signature[3]=0;
        memcpy(hss_signature+4,signature_value,signature_value_length);
        bool ok=hhss_verify(hss_signature,hss_signature_length,message,message_length,normalized,normalized_length);
        hfree(hss_signature);
        return ok;
    }
    return false;
}

static bool hx509_pq_verify(hx509_signature_algorithm_t algorithm,const hasn1_file_pem_slice_t *signature_algorithm,const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key,const uint8_t *message,size_t message_length)
{
    hx509_pq_algorithm_t params;
    if(!hx509_pq_algorithm_get(algorithm,&params))
    {
        return false;
    }
    const uint8_t *key_oid=NULL;
    size_t key_oid_length=0;
    if(!hx509_algorithm_identifier_oid_get(&key->data.pkey.algorithm,&key_oid,&key_oid_length)
            || !hx509_oid_equals(key_oid,key_oid_length,params.oid,params.oid_length))
    {
        /*
         * 签名算法与公钥算法不匹配。
         */
        return false;
    }
    /*
     * ML-DSA/SLH-DSA的AlgorithmIdentifier不允许携带参数。
     */
    if(!hx509_algorithm_identifier_parameters_absent(&key->data.pkey.algorithm)
            || (signature_algorithm!=NULL && !hx509_algorithm_identifier_parameters_absent(signature_algorithm)))
    {
        return false;
    }
    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&public_key,&public_key_length)
            || (public_key_length!=params.public_key_length))
    {
        return false;
    }
    const uint8_t *signature_value=NULL;
    size_t signature_value_length=0;
    if(!hx509_bit_string_value(signature,&signature_value,&signature_value_length)
            || (signature_value_length!=params.signature_length))
    {
        return false;
    }
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
        return hmldsa44_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
        return hmldsa65_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        return hmldsa87_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        return hslhdsa_sha2_128s_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        return hslhdsa_sha2_128f_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
        return hslhdsa_sha2_192s_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
        return hslhdsa_sha2_192f_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
        return hslhdsa_sha2_256s_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
        return hslhdsa_sha2_256f_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
        return hslhdsa_shake_128s_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        return hslhdsa_shake_128f_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
        return hslhdsa_shake_192s_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
        return hslhdsa_shake_192f_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
        return hslhdsa_shake_256s_verify(signature_value,message,message_length,public_key);
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        return hslhdsa_shake_256f_verify(signature_value,message,message_length,public_key);
    default:
        break;
    }
    return false;
}

static bool hx509_tlv_integer_bytes(const hx509_tlv_t *tlv,const uint8_t **value,size_t *length)
{
    if(!hx509_tlv_integer_unsigned(tlv))
    {
        return false;
    }
    const uint8_t *current=tlv->value;
    size_t current_length=tlv->value_length;
    while((current_length>0) && (current[0]==0))
    {
        current++;
        current_length--;
    }
    if(current_length==0)
    {
        static const uint8_t zero=0;
        *value=&zero;
        *length=1;
        return true;
    }
    *value=current;
    *length=current_length;
    return true;
}

static bool hx509_dsa_parameters_get(const hasn1_file_pem_slice_t *algorithm,hx509_tlv_t *p,hx509_tlv_t *q,hx509_tlv_t *g)
{
    if((algorithm==NULL) || (algorithm->data==NULL))
    {
        return false;
    }
    hx509_cursor_t cursor={algorithm->data,algorithm->length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence))
    {
        return false;
    }
    hx509_cursor_t algorithm_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t oid;
    hx509_tlv_t parameters;
    if(!hx509_cursor_next(&algorithm_cursor,&oid) || !hx509_tlv_is_oid(&oid))
    {
        return false;
    }
    if(!hx509_cursor_next(&algorithm_cursor,&parameters) || !hx509_tlv_is_sequence(&parameters))
    {
        return false;
    }
    hx509_cursor_t parameters_cursor={parameters.value,parameters.value_length};
    if(!hx509_cursor_next(&parameters_cursor,p) || !hx509_tlv_is_integer(p))
    {
        return false;
    }
    if(!hx509_cursor_next(&parameters_cursor,q) || !hx509_tlv_is_integer(q))
    {
        return false;
    }
    if(!hx509_cursor_next(&parameters_cursor,g) || !hx509_tlv_is_integer(g))
    {
        return false;
    }
    return (parameters_cursor.length==0) && (algorithm_cursor.length==0);
}

static bool hx509_gost_public_key_parse(const hasn1_file_pem_object_t *key,bool is512,const hgost_curve_t **curve_out,const uint8_t **public_out)
{
    if((key==NULL) || (curve_out==NULL) || (public_out==NULL))
    {
        return false;
    }
    hasn1_file_pem_pkey_algorithm_t expected=is512?HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512:HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256;
    if(key->data.pkey.algorithm_type!=expected)
    {
        return false;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    hx509_tlv_t parameters;
    bool has_parameters=false;
    if(!hx509_algorithm_identifier_parse(&key->data.pkey.algorithm,&oid,&oid_length,&parameters,&has_parameters))
    {
        return false;
    }
    const uint8_t *expected_oid=is512?hx509_oid_gost2012_512_key:hx509_oid_gost2012_256_key;
    size_t expected_oid_length=sizeof(hx509_oid_gost2012_256_key);
    if(!hx509_oid_equals(oid,oid_length,expected_oid,expected_oid_length) || !has_parameters)
    {
        return false;
    }
    const uint8_t *curve_oid=NULL;
    size_t curve_oid_length=0;
    if(hx509_tlv_is_sequence(&parameters))
    {
        hx509_cursor_t cursor={parameters.value,parameters.value_length};
        hx509_tlv_t curve_tlv;
        if(!hx509_cursor_next(&cursor,&curve_tlv) || !hx509_tlv_is_oid(&curve_tlv))
        {
            return false;
        }
        curve_oid=curve_tlv.value;
        curve_oid_length=curve_tlv.value_length;
        if(cursor.length!=0)
        {
            hx509_tlv_t digest_tlv;
            if(!hx509_cursor_next(&cursor,&digest_tlv) || !hx509_tlv_is_oid(&digest_tlv) || (cursor.length!=0))
            {
                return false;
            }
            static const uint8_t streebog256_oid[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x02};
            static const uint8_t streebog512_oid[]={0x2A,0x85,0x03,0x07,0x01,0x01,0x02,0x03};
            const uint8_t *expected_digest=is512?streebog512_oid:streebog256_oid;
            if(!hx509_oid_equals(digest_tlv.value,digest_tlv.value_length,expected_digest,sizeof(streebog256_oid)))
            {
                return false;
            }
        }
    }
    else if(hx509_tlv_is_oid(&parameters))
    {
        curve_oid=parameters.value;
        curve_oid_length=parameters.value_length;
    }
    else
    {
        return false;
    }
    hgost_curve_id_t curve_id=HGOST_CURVE_UNKNOWN;
    if(!hgost_curve_id_from_oid(curve_oid,curve_oid_length,&curve_id))
    {
        return false;
    }
    const hgost_curve_t *curve=hgost_curve_get(curve_id);
    if((curve==NULL) || (curve->bytes!=(is512?64u:32u)))
    {
        return false;
    }
    const uint8_t *bits=NULL;
    size_t bits_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&bits,&bits_length))
    {
        return false;
    }
    const uint8_t *public_key=bits;
    size_t public_key_length=bits_length;
    if((bits_length>0) && (bits[0]==0x04))
    {
        hx509_cursor_t cursor={bits,bits_length};
        hx509_tlv_t point_tlv;
        if(hx509_cursor_next(&cursor,&point_tlv) && hx509_tlv_is_octet_string(&point_tlv)
                && (cursor.length==0) && (point_tlv.value_length==(2*curve->bytes)))
        {
            public_key=point_tlv.value;
            public_key_length=point_tlv.value_length;
        }
    }
    if((public_key_length!=(2*curve->bytes)) || !hgost_public_key_check(curve,public_key))
    {
        return false;
    }
    *curve_out=curve;
    *public_out=public_key;
    return true;
}

static bool hx509_gost_verify(hx509_signature_algorithm_t algorithm,const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key,const uint8_t *message,size_t message_length)
{
    bool is512=(algorithm==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512);
    const hgost_curve_t *curve=NULL;
    const uint8_t *public_key=NULL;
    if(!hx509_gost_public_key_parse(key,is512,&curve,&public_key))
    {
        return false;
    }
    const uint8_t *signature_value=NULL;
    size_t signature_length=0;
    if(!hx509_bit_string_value(signature,&signature_value,&signature_length))
    {
        return false;
    }
    size_t bytes=curve->bytes;
    if(signature_length!=(2*bytes))
    {
        return false;
    }
    uint8_t rs[128];
    for(size_t i=0;i<bytes;i++)
    {
        rs[i]=signature_value[2*bytes-1-i];
        rs[bytes+i]=signature_value[bytes-1-i];
    }
    uint8_t digest[64];
    bool ok=false;
    if(is512)
    {
        ok=(hstreebog512(message,message_length,digest)==0) && hgost_verify_digest(curve,public_key,digest,bytes,rs);
    }
    else
    {
        ok=(hstreebog256(message,message_length,digest)==0) && hgost_verify_digest(curve,public_key,digest,bytes,rs);
    }
    hsecure_zero(rs,sizeof(rs));
    hsecure_zero(digest,sizeof(digest));
    return ok;
}

static bool hx509_dsa_verify(hx509_digest_algorithm_t digest,const uint8_t *hash,size_t hash_length,const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key)
{
    (void)digest;
    hx509_tlv_t p_tlv,q_tlv,g_tlv;
    if(!hx509_dsa_parameters_get(&key->data.pkey.algorithm,&p_tlv,&q_tlv,&g_tlv))
    {
        return false;
    }
    const uint8_t *p=NULL,*q=NULL,*g=NULL,*y=NULL;
    size_t p_length=0,q_length=0,g_length=0,y_length=0;
    if(!hx509_tlv_integer_bytes(&p_tlv,&p,&p_length)
            || !hx509_tlv_integer_bytes(&q_tlv,&q,&q_length)
            || !hx509_tlv_integer_bytes(&g_tlv,&g,&g_length))
    {
        return false;
    }
    if((p_length>HDSA_MAX_P_BYTES) || (q_length>HDSA_MAX_Q_BYTES) || (g_length>HDSA_MAX_P_BYTES))
    {
        return false;
    }

    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    if(!hx509_bit_string_value(&key->data.pkey.public_key,&public_key,&public_key_length))
    {
        return false;
    }
    hx509_cursor_t public_key_cursor={public_key,public_key_length};
    hx509_tlv_t y_tlv;
    if(!hx509_cursor_next(&public_key_cursor,&y_tlv) || !hx509_tlv_is_integer(&y_tlv))
    {
        return false;
    }
    if(public_key_cursor.length!=0)
    {
        return false;
    }
    if(!hx509_tlv_integer_bytes(&y_tlv,&y,&y_length) || (y_length>HDSA_MAX_P_BYTES))
    {
        return false;
    }

    const uint8_t *signature_der=NULL;
    size_t signature_der_length=0;
    if(!hx509_bit_string_value(signature,&signature_der,&signature_der_length))
    {
        return false;
    }
    uint8_t raw_signature[HDSA_SIGNATURE_SIZE];
    size_t raw_signature_length=q_length*2;
    if((raw_signature_length==0) || (raw_signature_length>sizeof(raw_signature)))
    {
        return false;
    }
    if(!hdsa_signature_from_der(signature_der,signature_der_length,raw_signature,&raw_signature_length))
    {
        return false;
    }

    hdsa_key_t dsa_key;
    memset(&dsa_key,0,sizeof(dsa_key));
    memcpy(dsa_key.p,p,p_length);
    dsa_key.p_length=p_length;
    memcpy(dsa_key.q,q,q_length);
    dsa_key.q_length=q_length;
    memcpy(dsa_key.g,g,g_length);
    dsa_key.g_length=g_length;
    memcpy(dsa_key.y,y,y_length);
    dsa_key.y_length=y_length;

    hdsa_context_t *ctx=hdsa_context_create();
    if(ctx==NULL)
    {
        return false;
    }
    bool ok=hdsa_verify(ctx,&dsa_key,hash,hash_length,raw_signature,raw_signature_length)!=0;
    hdsa_context_destroy(ctx);
    return ok;
}

static hx509_digest_algorithm_t hx509_digest_algorithm_from_oid(const uint8_t *oid,size_t oid_length)
{
    for(int digest=HX509_DIGEST_ALGORITHM_MD5; digest<=HX509_DIGEST_ALGORITHM_SM3; digest++)
    {
        uint8_t current_oid[16];
        size_t current_oid_length=sizeof(current_oid);
        if(hx509_digest_oid_get((hx509_digest_algorithm_t)digest,current_oid,&current_oid_length)
                && hx509_oid_equals(oid,oid_length,current_oid,current_oid_length))
        {
            return (hx509_digest_algorithm_t)digest;
        }
    }
    return HX509_DIGEST_ALGORITHM_NONE;
}

static bool hx509_hash_algorithm_get(const uint8_t *data,size_t length,hx509_digest_algorithm_t *digest)
{
    if((data==NULL) || (digest==NULL))
    {
        return false;
    }
    hx509_cursor_t cursor={data,length};
    hx509_tlv_t sequence;
    if(!hx509_cursor_next(&cursor,&sequence) || !hx509_tlv_is_sequence(&sequence) || (cursor.length!=0))
    {
        return false;
    }
    hx509_cursor_t algorithm_cursor={sequence.value,sequence.value_length};
    hx509_tlv_t oid;
    if(!hx509_cursor_next(&algorithm_cursor,&oid) || !hx509_tlv_is_oid(&oid))
    {
        return false;
    }
    if(algorithm_cursor.length!=0)
    {
        hx509_tlv_t parameters;
        if(!hx509_cursor_next(&algorithm_cursor,&parameters)
                || !hx509_tlv_is_null(&parameters)
                || (parameters.value_length!=0)
                || (algorithm_cursor.length!=0))
        {
            return false;
        }
    }
    *digest=hx509_digest_algorithm_from_oid(oid.value,oid.value_length);
    return *digest!=HX509_DIGEST_ALGORITHM_NONE;
}

static bool hx509_pss_params_parse(const hasn1_file_pem_slice_t *algorithm,hx509_pss_params_t *params,bool require_parameters)
{
    if((algorithm==NULL) || (params==NULL))
    {
        return false;
    }
    memset(params,0,sizeof(*params));
    params->hash=HX509_DIGEST_ALGORITHM_SHA1;
    params->mgf_hash=HX509_DIGEST_ALGORITHM_SHA1;
    params->salt_length=20;
    params->has_parameters=false;

    const uint8_t *oid=NULL;
    size_t oid_length=0;
    hx509_tlv_t parameters;
    bool has_parameters=false;
    if(!hx509_algorithm_identifier_parse(algorithm,&oid,&oid_length,&parameters,&has_parameters))
    {
        return false;
    }
    if(!hx509_oid_equals(oid,oid_length,hx509_oid_rsa_pss,sizeof(hx509_oid_rsa_pss)))
    {
        return false;
    }
    if(!has_parameters)
    {
        return !require_parameters;
    }
    if(!hx509_tlv_is_sequence(&parameters))
    {
        return false;
    }
    params->has_parameters=true;

    hx509_digest_algorithm_t mgf_hash=HX509_DIGEST_ALGORITHM_NONE;
    hx509_cursor_t parameters_cursor={parameters.value,parameters.value_length};
    hx509_tlv_t field;
    uint64_t last_tag=0;
    bool has_last_tag=false;
    while(hx509_cursor_next(&parameters_cursor,&field))
    {
        if(hasn1_ber_type_class_get(&field.type)!=HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC)
        {
            return false;
        }
        uint64_t tag=hasn1_ber_type_tag_get(&field.type);
        if((tag>3) || (has_last_tag && (tag<=last_tag)))
        {
            return false;
        }
        has_last_tag=true;
        last_tag=tag;
        bool constructed=(hasn1_ber_type_p_c_get(&field.type)==HASN1_BER_TYPE_CONSTRUCTED);
        switch(tag)
        {
        case 0:
        {
            if(!constructed)
            {
                return false;
            }
            hx509_digest_algorithm_t hash=HX509_DIGEST_ALGORITHM_NONE;
            if(!hx509_hash_algorithm_get(field.value,field.value_length,&hash) || (hash==HX509_DIGEST_ALGORITHM_SHA1))
            {
                return false;
            }
            params->hash=hash;
        }
        break;
        case 1:
        {
            if(!constructed)
            {
                return false;
            }
            hx509_cursor_t mgf_cursor={field.value,field.value_length};
            hx509_tlv_t mgf_sequence;
            if(!hx509_cursor_next(&mgf_cursor,&mgf_sequence) || !hx509_tlv_is_sequence(&mgf_sequence) || (mgf_cursor.length!=0))
            {
                return false;
            }
            hx509_cursor_t mgf_algorithm_cursor={mgf_sequence.value,mgf_sequence.value_length};
            hx509_tlv_t mgf_oid;
            hx509_tlv_t mgf_parameters;
            if(!hx509_cursor_next(&mgf_algorithm_cursor,&mgf_oid) || !hx509_tlv_is_oid(&mgf_oid))
            {
                return false;
            }
            /*
             * MGF1的AlgorithmIdentifier必须使用id-mgf1。
             */
            if(!hx509_tlv_oid_equals(&mgf_oid,hx509_oid_mgf1,sizeof(hx509_oid_mgf1)))
            {
                return false;
            }
            if(!hx509_cursor_next(&mgf_algorithm_cursor,&mgf_parameters) || !hx509_tlv_is_sequence(&mgf_parameters) || (mgf_algorithm_cursor.length!=0))
            {
                return false;
            }
            if(!hx509_hash_algorithm_get(mgf_parameters.raw,mgf_parameters.length,&mgf_hash) || (mgf_hash==HX509_DIGEST_ALGORITHM_SHA1))
            {
                return false;
            }
            params->mgf_hash=mgf_hash;
        }
        break;
        case 2:
        {
            if(!constructed)
            {
                return false;
            }
            hx509_cursor_t integer_cursor={field.value,field.value_length};
            hx509_tlv_t integer;
            if(!hx509_cursor_next(&integer_cursor,&integer) || !hx509_tlv_is_integer(&integer) || (integer_cursor.length!=0))
            {
                return false;
            }
            const uint8_t *value=NULL;
            size_t value_length=0;
            if(!hx509_tlv_integer_bytes(&integer,&value,&value_length) || (value_length>sizeof(size_t)))
            {
                return false;
            }
            size_t salt_length=0;
            for(size_t i=0; i<value_length; i++)
            {
                salt_length=(salt_length<<8)|value[i];
            }
            if(salt_length==20)
            {
                return false;
            }
            params->salt_length=salt_length;
        }
        break;
        case 3:
        {
            if(!constructed)
            {
                return false;
            }
            hx509_cursor_t integer_cursor={field.value,field.value_length};
            hx509_tlv_t integer;
            if(!hx509_cursor_next(&integer_cursor,&integer) || !hx509_tlv_is_integer(&integer) || (integer_cursor.length!=0))
            {
                return false;
            }
            const uint8_t *value=NULL;
            size_t value_length=0;
            if(!hx509_tlv_integer_bytes(&integer,&value,&value_length) || (value_length>sizeof(size_t)))
            {
                return false;
            }
            size_t trailer=0;
            for(size_t i=0; i<value_length; i++)
            {
                trailer=(trailer<<8)|value[i];
            }
            if(trailer!=1)
            {
                return false;
            }
            /* trailerField默认值为1,DER编码必须省略默认值 */
            return false;
        }
        default:
            return false;
        }
    }
    if(parameters_cursor.length!=0)
    {
        return false;
    }
    if(mgf_hash==HX509_DIGEST_ALGORITHM_NONE)
    {
        params->mgf_hash=HX509_DIGEST_ALGORITHM_SHA1;
    }
    return true;
}

static bool hx509_key_rsa_pss_restriction_get(const hasn1_file_pem_object_t *key,bool *is_pss,hx509_pss_params_t *params)
{
    if((is_pss==NULL) || (params==NULL))
    {
        return false;
    }
    *is_pss=false;
    memset(params,0,sizeof(*params));
    if((key==NULL) || (key->data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA))
    {
        return true;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    hx509_tlv_t parameters;
    bool has_parameters=false;
    if(!hx509_algorithm_identifier_parse(&key->data.pkey.algorithm,&oid,&oid_length,&parameters,&has_parameters))
    {
        return false;
    }
    if(hx509_oid_equals(oid,oid_length,hx509_oid_rsa_pss,sizeof(hx509_oid_rsa_pss)))
    {
        if(!hx509_pss_params_parse(&key->data.pkey.algorithm,params,false))
        {
            return false;
        }
        *is_pss=true;
        return true;
    }
    if(hx509_oid_equals(oid,oid_length,hx509_oid_rsa_encryption,sizeof(hx509_oid_rsa_encryption)))
    {
        return true;
    }
    return false;
}

static bool hx509_rsa_pss_verify(const hasn1_file_pem_slice_t *signature_algorithm,const hasn1_file_pem_slice_t *signature,const hasn1_file_pem_object_t *key,const uint8_t *message,size_t message_length)
{
    hx509_pss_params_t params;
    if(!hx509_pss_params_parse(signature_algorithm,&params,true))
    {
        return false;
    }
    bool key_pss=false;
    hx509_pss_params_t key_params;
    if(!hx509_key_rsa_pss_restriction_get(key,&key_pss,&key_params))
    {
        return false;
    }
    if(key_pss && key_params.has_parameters)
    {
        if((params.hash!=key_params.hash) || (params.mgf_hash!=key_params.mgf_hash)
                || (params.salt_length<key_params.salt_length))
        {
            return false;
        }
    }
    hpss_hash_algorithm_t hash;
    switch(params.hash)
    {
    case HX509_DIGEST_ALGORITHM_SHA1:
        hash=HPSS_HASH_SHA1;
        break;
    case HX509_DIGEST_ALGORITHM_SHA224:
        hash=HPSS_HASH_SHA224;
        break;
    case HX509_DIGEST_ALGORITHM_SHA256:
        hash=HPSS_HASH_SHA256;
        break;
    case HX509_DIGEST_ALGORITHM_SHA384:
        hash=HPSS_HASH_SHA384;
        break;
    case HX509_DIGEST_ALGORITHM_SHA512:
        hash=HPSS_HASH_SHA512;
        break;
    default:
        return false;
    }
    hpss_hash_algorithm_t mgf1_hash;
    switch(params.mgf_hash)
    {
    case HX509_DIGEST_ALGORITHM_SHA1:
        mgf1_hash=HPSS_HASH_SHA1;
        break;
    case HX509_DIGEST_ALGORITHM_SHA224:
        mgf1_hash=HPSS_HASH_SHA224;
        break;
    case HX509_DIGEST_ALGORITHM_SHA256:
        mgf1_hash=HPSS_HASH_SHA256;
        break;
    case HX509_DIGEST_ALGORITHM_SHA384:
        mgf1_hash=HPSS_HASH_SHA384;
        break;
    case HX509_DIGEST_ALGORITHM_SHA512:
        mgf1_hash=HPSS_HASH_SHA512;
        break;
    default:
        return false;
    }

    if(key->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        return false;
    }
    const uint8_t *modulus=NULL;
    const uint8_t *exponent=NULL;
    size_t modulus_length=0;
    size_t exponent_length=0;
    if(!hx509_integer_slice(&key->data.rsa_public_key.modulus,&modulus,&modulus_length)
            || !hx509_integer_slice(&key->data.rsa_public_key.public_exponent,&exponent,&exponent_length))
    {
        return false;
    }
    if((modulus_length>(SIZE_MAX/8)) || (exponent_length>modulus_length))
    {
        return false;
    }
    if(!hpss_rsa_modulus_policy_check(modulus,modulus_length,NULL,NULL)
            || !hpss_rsa_public_exponent_policy_check(exponent,exponent_length,modulus_length))
    {
        return false;
    }
    size_t key_bytes=hrsa_key_bytes(modulus_length*8);
    if((key_bytes==0) || (key_bytes!=modulus_length))
    {
        return false;
    }
    if(params.salt_length>key_bytes)
    {
        return false;
    }
    const uint8_t *signature_value=NULL;
    size_t signature_length=0;
    if(!hx509_bit_string_value(signature,&signature_value,&signature_length))
    {
        return false;
    }

    hpss_dynamic_key_t pss_key;
    memset(&pss_key,0,sizeof(pss_key));
    pss_key.n=modulus;
    pss_key.n_length=modulus_length;
    pss_key.e=exponent;
    pss_key.e_length=exponent_length;

    hpss_dynamic_context_t *ctx=hpss_dynamic_context_create(key_bytes);
    if(ctx==NULL)
    {
        return false;
    }
    bool ok=hpss_dynamic_verify_with_salt_length_ex(ctx,hash,mgf1_hash,message,message_length,&pss_key,signature_value,signature_length,params.salt_length);
    hpss_dynamic_context_destroy(ctx);
    return ok;
}

static bool hx509_verify_signature_core(hasn1_file_pem_object_t *key,hx509_signature_algorithm_t algorithm,const hasn1_file_pem_slice_t *signature_algorithm,const hasn1_file_pem_slice_t *signature,const uint8_t *message,size_t message_length);

static bool hx509_certificate_verify_internal(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_spki,size_t issuer_spki_length)
{
    hasn1_file_pem_object_t certificate;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&certificate,NULL,NULL))
    {
        return false;
    }
    if(certificate.type != HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE)
    {
        return false;
    }
    hx509_signature_algorithm_t algorithm=hx509_signature_algorithm_get(cert_der,cert_length);
    if(algorithm == HX509_SIGNATURE_ALGORITHM_UNKNOWN)
    {
        return false;
    }
    hasn1_file_pem_object_t key;
    if(!hasn1_file_pem_parse_object(issuer_spki,issuer_spki_length,"PUBLIC KEY",&key,NULL,NULL))
    {
        return false;
    }
    if(key.type != HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
    {
        return false;
    }
    const hasn1_file_pem_slice_t *tbs_algorithm=&certificate.data.certificate.tbs_signature_algorithm;
    const hasn1_file_pem_slice_t *signature_algorithm=&certificate.data.certificate.signature_algorithm;
    if((tbs_algorithm->data==NULL) || (tbs_algorithm->length==0)
            || (tbs_algorithm->length!=signature_algorithm->length)
            || (memcmp(tbs_algorithm->data,signature_algorithm->data,tbs_algorithm->length)!=0))
    {
        /*
         * TBS Certificate与Certificate的signature AlgorithmIdentifier必须一致。
         */
        return false;
    }
    const uint8_t *message=certificate.data.certificate.tbs_certificate.data;
    size_t message_length=certificate.data.certificate.tbs_certificate.length;
    const hasn1_file_pem_slice_t *signature=&certificate.data.certificate.signature;
    return hx509_verify_signature_core(&key,algorithm,signature_algorithm,signature,message,message_length);
}

static bool hx509_verify_raw_signature(const hasn1_file_pem_slice_t *signature_algorithm,const hasn1_file_pem_slice_t *signature,const uint8_t *message,size_t message_length,const uint8_t *issuer_spki,size_t issuer_spki_length)
{
    if((signature_algorithm==NULL) || (signature==NULL) || (issuer_spki==NULL))
    {
        return false;
    }
    hasn1_file_pem_object_t key;
    if(!hasn1_file_pem_parse_object(issuer_spki,issuer_spki_length,"PUBLIC KEY",&key,NULL,NULL)
            || (key.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return false;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    hx509_tlv_t parameters;
    bool has_parameters=false;
    if(!hx509_algorithm_identifier_parse(signature_algorithm,&oid,&oid_length,&parameters,&has_parameters))
    {
        return false;
    }
    hx509_signature_algorithm_t algorithm=hx509_signature_algorithm_from_oid(oid,oid_length);
    if(algorithm==HX509_SIGNATURE_ALGORITHM_UNKNOWN)
    {
        return false;
    }
    return hx509_verify_signature_core(&key,algorithm,signature_algorithm,signature,message,message_length);
}

bool hx509_public_key_verify(const uint8_t *spki,size_t spki_length,const uint8_t *signature_algorithm,size_t signature_algorithm_length,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length)
{
    if((spki==NULL) || (signature_algorithm==NULL) || (signature==NULL))
    {
        return false;
    }
    if(message==NULL)
    {
        if(message_length!=0)
        {
            return false;
        }
        message=(const uint8_t *)"";
    }
    /*
     * SLH-DSA最大签名为49856字节,此处上限取65536字节。
     */
    if(signature_length > 65536)
    {
        return false;
    }
    size_t content_length=1+signature_length;
    size_t header_length=0;
    if(content_length < 128)
    {
        header_length=2;
    }
    else if(content_length < 256)
    {
        header_length=3;
    }
    else if(content_length <= 0xFFFF)
    {
        header_length=4;
    }
    else
    {
        header_length=5;
    }
    size_t bit_string_length=header_length+content_length;
    uint8_t *bit_string=(uint8_t *)hmalloc(bit_string_length);
    if(bit_string==NULL)
    {
        return false;
    }
    size_t offset=0;
    bit_string[offset++]=0x03;
    if(content_length < 128)
    {
        bit_string[offset++]=(uint8_t)content_length;
    }
    else if(content_length < 256)
    {
        bit_string[offset++]=0x81;
        bit_string[offset++]=(uint8_t)content_length;
    }
    else if(content_length <= 0xFFFF)
    {
        bit_string[offset++]=0x82;
        bit_string[offset++]=(uint8_t)(content_length>>8);
        bit_string[offset++]=(uint8_t)content_length;
    }
    else
    {
        bit_string[offset++]=0x83;
        bit_string[offset++]=(uint8_t)(content_length>>16);
        bit_string[offset++]=(uint8_t)(content_length>>8);
        bit_string[offset++]=(uint8_t)content_length;
    }
    bit_string[offset++]=0;
    memcpy(bit_string+offset,signature,signature_length);
    offset+=signature_length;

    hasn1_file_pem_slice_t algorithm_slice;
    algorithm_slice.data=signature_algorithm;
    algorithm_slice.length=signature_algorithm_length;
    hasn1_file_pem_slice_t signature_slice;
    signature_slice.data=bit_string;
    signature_slice.length=offset;
    bool ok=hx509_verify_raw_signature(&algorithm_slice,&signature_slice,message,message_length,spki,spki_length);
    hfree(bit_string);
    return ok;
}

bool hx509_pss_parameters_parse(const uint8_t *algorithm,size_t algorithm_length,hx509_pss_parameters_t *params)
{
    if((algorithm==NULL) || (algorithm_length==0) || (params==NULL))
    {
        return false;
    }
    hasn1_file_pem_slice_t algorithm_slice;
    algorithm_slice.data=algorithm;
    algorithm_slice.length=algorithm_length;
    return hx509_pss_params_parse(&algorithm_slice,params,false);
}

static bool hx509_signature_algorithm_parameters_valid(hx509_signature_algorithm_t algorithm,const hasn1_file_pem_slice_t *signature_algorithm)
{
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    hx509_tlv_t parameters;
    bool has_parameters=false;
    if(!hx509_algorithm_identifier_parse(signature_algorithm,&oid,&oid_length,&parameters,&has_parameters))
    {
        return false;
    }
    if(hx509_signature_algorithm_from_oid(oid,oid_length)!=algorithm)
    {
        return false;
    }
    bool parameters_null=has_parameters && hx509_tlv_is_null(&parameters) && (parameters.value_length==0);
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_PSS:
        return has_parameters && hx509_tlv_is_sequence(&parameters);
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
        return !has_parameters || parameters_null;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
    case HX509_SIGNATURE_ALGORITHM_ED25519:
    case HX509_SIGNATURE_ALGORITHM_SM2_SM3:
    case HX509_SIGNATURE_ALGORITHM_ED448:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_HSS_LMS:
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
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256:
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:
        return !has_parameters;
    default:
        break;
    }
    return false;
}

static bool hx509_verify_signature_core(hasn1_file_pem_object_t *key,hx509_signature_algorithm_t algorithm,const hasn1_file_pem_slice_t *signature_algorithm,const hasn1_file_pem_slice_t *signature,const uint8_t *message,size_t message_length)
{
    if(!hx509_signature_algorithm_parameters_valid(algorithm,signature_algorithm))
    {
        return false;
    }
    bool key_pss=false;
    hx509_pss_params_t key_pss_params;
    if(!hx509_key_rsa_pss_restriction_get(key,&key_pss,&key_pss_params))
    {
        return false;
    }
    if(key_pss && (algorithm!=HX509_SIGNATURE_ALGORITHM_RSA_PSS))
    {
        return false;
    }
    if(algorithm==HX509_SIGNATURE_ALGORITHM_HSS_LMS)
    {
        return hx509_hss_signature_verify(signature_algorithm,signature,key,message,message_length);
    }
    if(hx509_signature_algorithm_is_pq(algorithm))
    {
        return hx509_pq_verify(algorithm,signature_algorithm,signature,key,message,message_length);
    }
    hx509_digest_algorithm_t digest=hx509_signature_digest_from_algorithm(algorithm);
    if(algorithm == HX509_SIGNATURE_ALGORITHM_ED25519)
    {
        return (key->data.pkey.algorithm_type == HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
               && hx509_ed25519_verify(signature,key,message,message_length);
    }
    if(algorithm == HX509_SIGNATURE_ALGORITHM_SM2_SM3)
    {
        return (key->data.pkey.algorithm_type == HASN1_FILE_PEM_PKEY_ALGORITHM_SM2)
               && hx509_sm2_verify(signature,key,message,message_length);
    }
    if((algorithm == HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256)
            || (algorithm == HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512))
    {
        return hx509_gost_verify(algorithm,signature,key,message,message_length);
    }
    if(algorithm == HX509_SIGNATURE_ALGORITHM_ED448)
    {
        return (key->data.pkey.algorithm_type == HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
               && hx509_ed448_verify(signature,key,message,message_length);
    }
    if(algorithm == HX509_SIGNATURE_ALGORITHM_RSA_PSS)
    {
        return hx509_rsa_pss_verify(signature_algorithm,signature,key,message,message_length);
    }
    uint8_t hash[64]= {0};
    size_t hash_length=0;
    if(!hx509_digest_compute(digest,message,message_length,hash,&hash_length))
    {
        return false;
    }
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
    {
        if(key->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
        {
            return false;
        }
        const uint8_t *modulus=NULL;
        const uint8_t *exponent=NULL;
        size_t modulus_length=0,exponent_length=0;
        if(!hx509_integer_slice(&key->data.rsa_public_key.modulus,&modulus,&modulus_length)
                || !hx509_integer_slice(&key->data.rsa_public_key.public_exponent,&exponent,&exponent_length))
        {
            return false;
        }
        const uint8_t *signature_value=NULL;
        size_t signature_length=0;
        if(!hx509_bit_string_value(signature,&signature_value,&signature_length))
        {
            return false;
        }
        return hx509_rsa_verify(digest,hash,hash_length,signature_value,signature_length,modulus,modulus_length,exponent,exponent_length);
    }
    break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
    {
        if(key->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
        {
            return false;
        }
        return hx509_ecdsa_verify(algorithm,digest,hash,hash_length,signature,key);
    }
    break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512:
    {
        if(key->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
        {
            return false;
        }
        return hx509_dsa_verify(digest,hash,hash_length,signature,key);
    }
    break;
    default:
        break;
    }
    return false;
}

bool hx509_certificate_verify(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_spki,size_t issuer_spki_length)
{
    return hx509_certificate_verify_internal(cert_der,cert_length,issuer_spki,issuer_spki_length);
}

bool hx509_certificate_verify_self(const uint8_t *cert_der,size_t cert_length)
{
    hasn1_file_pem_object_t certificate;
    if(!hasn1_file_pem_parse_object(cert_der,cert_length,"CERTIFICATE",&certificate,NULL,NULL))
    {
        return false;
    }
    hasn1_file_pem_slice_t spki=certificate.data.certificate.subject_public_key_info;
    return hx509_certificate_verify_internal(cert_der,cert_length,spki.data,spki.length);
}

