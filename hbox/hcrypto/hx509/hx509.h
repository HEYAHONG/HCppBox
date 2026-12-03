/***************************************************************
 * Name:      hx509.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_API_H__
#define __HX509_API_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "../hrsa/hpss.h"
#include "../hdsa/hdsa.h"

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
    HX509_SIGNATURE_ALGORITHM_RSA_PSS              = 31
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
    HX509_DIGEST_ALGORITHM_SM3                     = 13
}   hx509_digest_algorithm_t;

/** \brief 获取证书签名算法
 *
 * \param cert_der const uint8_t* 证书DER
 * \param cert_length size_t      证书DER长度
 * \return hx509_signature_algorithm_t 签名算法
 */
hx509_signature_algorithm_t hx509_signature_algorithm_get(const uint8_t *cert_der,size_t cert_length);

/** \brief 获取证书签名摘要算法
 *
 * \param cert_der const uint8_t* 证书DER
 * \param cert_length size_t      证书DER长度
 * \return hx509_digest_algorithm_t 摘要算法
 */
hx509_digest_algorithm_t hx509_signature_digest_get(const uint8_t *cert_der,size_t cert_length);

/** \brief 验证证书签名
 *
 * \param cert_der const uint8_t*           证书DER
 * \param cert_length size_t                证书DER长度
 * \param issuer_spki const uint8_t*        签发者SubjectPublicKeyInfo DER
 * \param issuer_spki_length size_t         签发者SubjectPublicKeyInfo DER长度
 * \return bool 是否验证通过
 */
bool hx509_certificate_verify(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_spki,size_t issuer_spki_length);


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
    HX509_EC_CURVE_UNKNOWN              = 6
}   hx509_ec_curve_t;

/** \brief 签名私钥
 */
typedef struct
{
    const uint8_t *rsa_n;
    size_t rsa_n_length;
    const uint8_t *rsa_e;
    size_t rsa_e_length;
    const uint8_t *rsa_d;
    size_t rsa_d_length;
    hpss_hash_algorithm_t pss_hash;
    size_t pss_salt_length;
    hx509_ec_curve_t ec_curve;
    const uint8_t *ec_private_key;
    size_t ec_private_key_length;
    const uint8_t *eddsa_secret;
    size_t eddsa_secret_length;
    const uint8_t *sm2_private_key;
    size_t sm2_private_key_length;
    const hdsa_key_t *dsa_key;
}   hx509_private_key_t;

/** \brief 对证书TBS签名
 *
 * \param algorithm hx509_signature_algorithm_t 签名算法
 * \param tbs const uint8_t* TBS DER
 * \param tbs_length size_t TBS长度
 * \param key const hx509_private_key_t* 私钥
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 */
bool hx509_tbs_sign(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length);

/** \brief 获取证书有效期
 */
bool hx509_certificate_validity_get(const uint8_t *cert_der,size_t cert_length,hx509_time_t *not_before,hx509_time_t *not_after);

/** \brief 判断证书在指定时间是否有效
 */
bool hx509_certificate_is_valid_at(const uint8_t *cert_der,size_t cert_length,int64_t unix_time);

/** \brief 判断证书当前是否有效
 */
bool hx509_certificate_is_valid_now(const uint8_t *cert_der,size_t cert_length);

/** \brief 获取BasicConstraints
 */
bool hx509_certificate_basic_constraints_get(const uint8_t *cert_der,size_t cert_length,bool *is_ca,int *path_length);

/** \brief 获取KeyUsage
 */
bool hx509_certificate_key_usage_get(const uint8_t *cert_der,size_t cert_length,uint16_t *key_usage);

/** \brief 判断EKU是否包含指定OID
 */
bool hx509_certificate_extended_key_usage_has(const uint8_t *cert_der,size_t cert_length,const uint8_t *oid,size_t oid_length);

/** \brief 检查名称约束
 *
 * \param cert_der const uint8_t* 叶证书DER
 * \param cert_length size_t 叶证书DER长度
 * \param issuer_der const uint8_t* 签发者证书DER
 * \param issuer_length size_t 签发者证书DER长度
 * \return bool 是否符合名称约束
 */
bool hx509_certificate_name_constraints_check(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_der,size_t issuer_length);

/** \brief 使用Base CRL与Delta CRL检查证书
 */
bool hx509_certificate_check_crl_delta(const uint8_t *cert_der,size_t cert_length,const uint8_t *base_crl_der,size_t base_crl_length,const uint8_t *delta_crl_der,size_t delta_crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,bool *revoked);

/** \brief 检查CRL
 *
 * \param cert_der const uint8_t* 证书DER
 * \param cert_length size_t 证书DER长度
 * \param crl_der const uint8_t* CRL DER
 * \param crl_length size_t CRL DER长度
 * \param issuer_spki const uint8_t* 签发者SubjectPublicKeyInfo DER
 * \param issuer_spki_length size_t 签发者SubjectPublicKeyInfo DER长度
 * \param revoked bool* 是否已吊销
 * \return bool 是否成功
 */
bool hx509_certificate_check_crl(const uint8_t *cert_der,size_t cert_length,const uint8_t *crl_der,size_t crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,bool *revoked);

/** \brief OCSP证书状态
 */
typedef enum
{
    HX509_OCSP_STATUS_GOOD      = 0,
    HX509_OCSP_STATUS_REVOKED   = 1,
    HX509_OCSP_STATUS_UNKNOWN   = 2
}   hx509_ocsp_cert_status_t;

/** \brief 使用OCSP响应检查证书状态
 *
 * \param cert_der const uint8_t* 证书DER
 * \param cert_length size_t 证书DER长度
 * \param issuer_der const uint8_t* 签发者证书DER
 * \param issuer_length size_t 签发者证书DER长度
 * \param ocsp_der const uint8_t* OCSPResponse DER
 * \param ocsp_length size_t OCSPResponse DER长度
 * \param status hx509_ocsp_cert_status_t* 证书状态
 * \return bool 是否成功
 */
bool hx509_certificate_check_ocsp(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_der,size_t issuer_length,const uint8_t *ocsp_der,size_t ocsp_length,hx509_ocsp_cert_status_t *status);

/** \brief 路径验证结果
 */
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

typedef struct hx509_policy_tree hx509_policy_tree_t;

typedef struct
{
    const hx509_policy_oid_t *initial_policies;
    size_t initial_policy_count;
    bool initial_explicit_policy;
    bool initial_policy_mapping_inhibit;
    bool initial_any_policy_inhibit;
    size_t max_depth;
}   hx509_policy_tree_params_t;

/** \brief 创建策略树
 *
 * 使用hmalloc分配内存,需使用hx509_policy_tree_free释放。
 */
hx509_policy_tree_t *hx509_policy_tree_create(const hx509_policy_tree_params_t *params);

/** \brief 释放策略树及其全部节点
 */
void hx509_policy_tree_free(hx509_policy_tree_t *tree);

/** \brief 获取策略树中的策略数量
 */
size_t hx509_policy_tree_policy_count(const hx509_policy_tree_t *tree);

/** \brief 将证书策略应用到策略树
 */
bool hx509_policy_tree_apply(hx509_policy_tree_t *tree,const uint8_t *cert_der,size_t cert_length,bool is_ca);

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

typedef struct
{
    const hx509_certificate_der_t *trust_anchors;
    size_t trust_anchor_count;
    int64_t validation_time;
    size_t max_depth;
    const hx509_policy_oid_t *initial_policies;
    size_t initial_policy_count;
    bool initial_explicit_policy;
    bool initial_policy_mapping_inhibit;
    bool initial_any_policy_inhibit;
    hx509_revocation_mode_t revocation_mode;
    bool revocation_soft_fail;
    const hx509_certificate_der_t *crls;
    size_t crl_count;
    const hx509_certificate_der_t *delta_crls;
    size_t delta_crl_count;
    const hx509_certificate_der_t *ocsp_responses;
    size_t ocsp_response_count;
    hx509_key_purpose_t purpose;
}   hx509_path_validation_params_t;

typedef bool (*hx509_policy_qualifier_callback_t)(void *usr,const uint8_t *policy_oid,size_t policy_oid_length,const uint8_t *qualifier_oid,size_t qualifier_oid_length,const uint8_t *qualifier_value,size_t qualifier_value_length);

/** \brief 遍历证书CertificatePolicies与PolicyQualifierInfo
 */
bool hx509_certificate_policy_qualifiers_get(const uint8_t *cert_der,size_t cert_length,hx509_policy_qualifier_callback_t callback,void *usr);

/** \brief 检查证书是否匹配主机名
 *
 * 支持SAN dNSName通配符与IPv4/IPv6地址。
 */
bool hx509_certificate_match_hostname(const uint8_t *cert_der,size_t cert_length,const char *hostname);

typedef bool (*hx509_uri_callback_t)(void *usr,const uint8_t *uri,size_t uri_length);

/** \brief 获取证书CRL Distribution Points中的URI
 */
bool hx509_certificate_crl_distribution_points_get(const uint8_t *cert_der,size_t cert_length,hx509_uri_callback_t callback,void *usr);

/** \brief 获取证书AIA中的OCSP URI
 */
bool hx509_certificate_ocsp_responder_uris_get(const uint8_t *cert_der,size_t cert_length,hx509_uri_callback_t callback,void *usr);

/** \brief 证书路径验证(第一阶段)
 *
 * \param cert_der const uint8_t* 叶证书DER
 * \param cert_length size_t 叶证书DER长度
 * \param intermediates const hx509_certificate_der_t* 中间证书列表
 * \param intermediate_count size_t 中间证书数量
 * \param params const hx509_path_validation_params_t* 参数
 * \return hx509_path_validation_result_t 验证结果
 */
hx509_path_validation_result_t hx509_path_validate(const uint8_t *cert_der,size_t cert_length,const hx509_certificate_der_t *intermediates,size_t intermediate_count,const hx509_path_validation_params_t *params);

/** \brief 证书策略检查
 *
 * 检查有效期、BasicConstraints与KeyUsage。
 */
bool hx509_certificate_check_policy(const uint8_t *cert_der,size_t cert_length,int64_t unix_time,bool require_ca,uint16_t required_key_usage);

/** \brief 验证证书链
 *
 * 从叶证书开始,在CA证书列表中查找签发者并逐级验签,直到自签名根证书。
 * 链验证过程中的动态内存使用hmalloc/hfree。
 *
 * \param cert_der const uint8_t* 叶证书DER
 * \param cert_length size_t      叶证书DER长度
 * \param ca_certificates const hx509_certificate_der_t* CA证书列表
 * \param ca_count size_t         CA证书数量
 * \return bool 是否验证通过
 */
bool hx509_certificate_verify_chain(const uint8_t *cert_der,size_t cert_length,const hx509_certificate_der_t *ca_certificates,size_t ca_count);

/** \brief 使用证书自身公钥验证签名(自签名证书)
 *
 * \param cert_der const uint8_t* 证书DER
 * \param cert_length size_t      证书DER长度
 * \return bool 是否验证通过
 */
bool hx509_certificate_verify_self(const uint8_t *cert_der,size_t cert_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_API_H__
