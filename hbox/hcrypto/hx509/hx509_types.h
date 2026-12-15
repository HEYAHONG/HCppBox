/***************************************************************
 * Name:      hx509_types.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_TYPES_H__
#define __HX509_TYPES_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 证书签名算法
 */
typedef enum
{
    HX509_SIGNATURE_ALGORITHM_UNKNOWN              = 0,
    HX509_SIGNATURE_ALGORITHM_RSA_MD5              = 1,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA1             = 2,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA224           = 3,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA256           = 4,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA384           = 5,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA512           = 6,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224       = 7,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256       = 8,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224         = 9,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256         = 10,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384         = 11,
    HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512         = 12,
    HX509_SIGNATURE_ALGORITHM_RSA_SM3              = 13,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1           = 14,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224         = 15,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256         = 16,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384         = 17,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512         = 18,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224       = 19,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256       = 20,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384       = 21,
    HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512       = 22,
    HX509_SIGNATURE_ALGORITHM_ED25519              = 23,
    HX509_SIGNATURE_ALGORITHM_SM2_SM3              = 24,
    HX509_SIGNATURE_ALGORITHM_ED448                = 25,
    HX509_SIGNATURE_ALGORITHM_DSA_SHA1             = 26,
    HX509_SIGNATURE_ALGORITHM_DSA_SHA224           = 27,
    HX509_SIGNATURE_ALGORITHM_DSA_SHA256           = 28,
    HX509_SIGNATURE_ALGORITHM_DSA_SHA384           = 29,
    HX509_SIGNATURE_ALGORITHM_DSA_SHA512           = 30,
    HX509_SIGNATURE_ALGORITHM_RSA_PSS              = 31,
    HX509_SIGNATURE_ALGORITHM_ML_DSA_44            = 32,
    HX509_SIGNATURE_ALGORITHM_ML_DSA_65            = 33,
    HX509_SIGNATURE_ALGORITHM_ML_DSA_87            = 34,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S    = 35,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F    = 36,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S    = 37,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F    = 38,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S    = 39,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F    = 40,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S   = 41,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F   = 42,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S   = 43,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F   = 44,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S   = 45,
    HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F   = 46,
    HX509_SIGNATURE_ALGORITHM_HSS_LMS              = 47,
    HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256  = 48,
    HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512  = 49
}   hx509_signature_algorithm_t;

/** \brief 摘要算法
 */
typedef enum
{
    HX509_DIGEST_ALGORITHM_NONE                    = 0,
    HX509_DIGEST_ALGORITHM_MD5                     = 1,
    HX509_DIGEST_ALGORITHM_SHA1                    = 2,
    HX509_DIGEST_ALGORITHM_SHA224                  = 3,
    HX509_DIGEST_ALGORITHM_SHA256                  = 4,
    HX509_DIGEST_ALGORITHM_SHA384                  = 5,
    HX509_DIGEST_ALGORITHM_SHA512                  = 6,
    HX509_DIGEST_ALGORITHM_SHA512_224              = 7,
    HX509_DIGEST_ALGORITHM_SHA512_256              = 8,
    HX509_DIGEST_ALGORITHM_SHA3_224                = 9,
    HX509_DIGEST_ALGORITHM_SHA3_256                = 10,
    HX509_DIGEST_ALGORITHM_SHA3_384                = 11,
    HX509_DIGEST_ALGORITHM_SHA3_512                = 12,
    HX509_DIGEST_ALGORITHM_SM3                     = 13,
    HX509_DIGEST_ALGORITHM_STREEBOG_256            = 14,
    HX509_DIGEST_ALGORITHM_STREEBOG_512            = 15
}   hx509_digest_algorithm_t;

/** \brief RSA-PSS参数
 */
typedef struct
{
    hx509_digest_algorithm_t hash;              /**< 摘要算法 */
    hx509_digest_algorithm_t mgf_hash;          /**< MGF1摘要算法 */
    size_t salt_length;                         /**< 盐长度 */
    bool has_parameters;                        /**< AlgorithmIdentifier是否携带PSS参数 */
}   hx509_pss_parameters_t;

/** \brief 证书DER
 */
typedef struct
{
    const uint8_t *der;
    size_t length;
}   hx509_certificate_der_t;

/** \brief 证书时间
 */
typedef struct
{
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
}   hx509_time_t;

/** \brief KeyUsage
 */
typedef enum
{
    HX509_KEY_USAGE_DIGITAL_SIGNATURE   = 0x0080,
    HX509_KEY_USAGE_NON_REPUDIATION     = 0x0040,
    HX509_KEY_USAGE_KEY_ENCIPHERMENT    = 0x0020,
    HX509_KEY_USAGE_DATA_ENCIPHERMENT   = 0x0010,
    HX509_KEY_USAGE_KEY_AGREEMENT       = 0x0008,
    HX509_KEY_USAGE_KEY_CERT_SIGN       = 0x0004,
    HX509_KEY_USAGE_CRL_SIGN            = 0x0002,
    HX509_KEY_USAGE_ENCIPHER_ONLY       = 0x0001,
    HX509_KEY_USAGE_DECIPHER_ONLY       = 0x8000
}   hx509_key_usage_t;

/** \brief 椭圆曲线
 */
typedef enum
{
    HX509_EC_CURVE_P224                 = 0,
    HX509_EC_CURVE_P256                 = 1,
    HX509_EC_CURVE_P384                 = 2,
    HX509_EC_CURVE_P521                 = 3,
    HX509_EC_CURVE_SECP256K1            = 4,
    HX509_EC_CURVE_BRAINPOOL_P256R1     = 5,
    HX509_EC_CURVE_BRAINPOOL_P384R1     = 6,
    HX509_EC_CURVE_BRAINPOOL_P512R1     = 7,
    HX509_EC_CURVE_UNKNOWN              = 8,
    HX509_EC_CURVE_C2PNB163V1           = 9,
    HX509_EC_CURVE_C2PNB163V2           = 10,
    HX509_EC_CURVE_C2PNB163V3           = 11,
    HX509_EC_CURVE_C2PNB176V1           = 12,
    HX509_EC_CURVE_C2TNB191V1           = 13,
    HX509_EC_CURVE_C2TNB191V2           = 14,
    HX509_EC_CURVE_C2TNB191V3           = 15,
    HX509_EC_CURVE_C2PNB208W1           = 16,
    HX509_EC_CURVE_C2TNB239V1           = 17,
    HX509_EC_CURVE_C2TNB239V2           = 18,
    HX509_EC_CURVE_C2TNB239V3           = 19,
    HX509_EC_CURVE_C2PNB272W1           = 20,
    HX509_EC_CURVE_C2PNB304W1           = 21,
    HX509_EC_CURVE_C2TNB359V1           = 22,
    HX509_EC_CURVE_C2PNB368W1           = 23,
    HX509_EC_CURVE_C2TNB431R1           = 24
}   hx509_ec_curve_t;

/** \brief OCSP证书状态
 */
typedef enum
{
    HX509_OCSP_STATUS_GOOD      = 0,
    HX509_OCSP_STATUS_REVOKED   = 1,
    HX509_OCSP_STATUS_UNKNOWN   = 2
}   hx509_ocsp_cert_status_t;

typedef enum
{
    HX509_PATH_VALIDATION_OK                        = 0,
    HX509_PATH_VALIDATION_ERROR_INVALID             = -1,
    HX509_PATH_VALIDATION_ERROR_EXPIRED             = -2,
    HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID       = -3,
    HX509_PATH_VALIDATION_ERROR_BAD_SIGNATURE       = -4,
    HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND    = -5,
    HX509_PATH_VALIDATION_ERROR_NOT_CA              = -6,
    HX509_PATH_VALIDATION_ERROR_PATH_LEN            = -7,
    HX509_PATH_VALIDATION_ERROR_KEY_USAGE           = -8,
    HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS    = -9,
    HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION  = -10,
    HX509_PATH_VALIDATION_ERROR_DEPTH               = -11,
    HX509_PATH_VALIDATION_ERROR_POLICY               = -12,
    HX509_PATH_VALIDATION_ERROR_REVOKED              = -13,
    HX509_PATH_VALIDATION_ERROR_REVOCATION_UNKNOWN   = -14,
    HX509_PATH_VALIDATION_ERROR_AKI                  = -15,
    HX509_PATH_VALIDATION_ERROR_PURPOSE              = -16
}   hx509_path_validation_result_t;

typedef struct
{
    const uint8_t *oid;
    size_t length;
}   hx509_policy_oid_t;

typedef enum
{
    HX509_PURPOSE_ANY               = 0,
    HX509_PURPOSE_SERVER_AUTH       = 1,
    HX509_PURPOSE_CLIENT_AUTH       = 2,
    HX509_PURPOSE_CODE_SIGNING      = 3,
    HX509_PURPOSE_EMAIL_PROTECTION  = 4,
    HX509_PURPOSE_OCSP_SIGNING      = 5
}   hx509_key_purpose_t;

typedef enum
{
    HX509_REVOCATION_MODE_NONE          = 0,
    HX509_REVOCATION_MODE_CRL           = 1,
    HX509_REVOCATION_MODE_OCSP          = 2,
    HX509_REVOCATION_MODE_CRL_OR_OCSP   = 3
}   hx509_revocation_mode_t;

typedef bool (*hx509_policy_qualifier_callback_t)(void *usr,const uint8_t *policy_oid,size_t policy_oid_length,const uint8_t *qualifier_oid,size_t qualifier_oid_length,const uint8_t *qualifier_value,size_t qualifier_value_length);

typedef bool (*hx509_uri_callback_t)(void *usr,const uint8_t *uri,size_t uri_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_TYPES_H__
