/***************************************************************
 * Name:      hasn1_x509.h
 * Purpose:   声明X.509扩展、CRL与OCSP的ASN.1接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HASN1_X509_H__
#define __HASN1_X509_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct
{
    const uint8_t *data;
    size_t length;
}   hasn1_x509_slice_t;

typedef struct
{
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
}   hasn1_x509_time_t;

/** \brief 解析ASN.1时间
 *
 * \param data const uint8_t* 完整时间TLV
 * \param length size_t 时间TLV长度
 * \param time hasn1_x509_time_t* 时间输出
 * \return bool 是否成功
 */
bool hasn1_x509_time_parse(const uint8_t *data,size_t length,hasn1_x509_time_t *time);

/** \brief 检查名称约束
 *
 * \param name_constraints const uint8_t* NameConstraints扩展值DER
 * \param name_constraints_length size_t 长度
 * \param subject_alt_names const uint8_t* SubjectAltName扩展值DER
 * \param subject_alt_names_length size_t 长度
 * \return bool 是否符合名称约束
 */
bool hasn1_x509_name_constraints_check(const uint8_t *name_constraints,size_t name_constraints_length,const uint8_t *subject_alt_names,size_t subject_alt_names_length);

/** \brief 检查名称约束(同时使用Subject DN)
 *
 * 始终使用Subject DN中的emailAddress检查email约束,并始终使用Subject DN检查directoryName约束。
 * 无SubjectAltName时,仅当Subject DN中的CN为合法DNS主机名或IPv4地址时才检查对应的DNS/IP约束。
 *
 * \param name_constraints const uint8_t* NameConstraints扩展值DER
 * \param name_constraints_length size_t 长度
 * \param subject_alt_names const uint8_t* SubjectAltName扩展值DER(可为NULL)
 * \param subject_alt_names_length size_t 长度
 * \param subject_dn const uint8_t* Subject Name完整DER(可为NULL)
 * \param subject_dn_length size_t 长度
 * \return bool 是否符合名称约束
 */
bool hasn1_x509_name_constraints_check_ex(const uint8_t *name_constraints,size_t name_constraints_length,const uint8_t *subject_alt_names,size_t subject_alt_names_length,const uint8_t *subject_dn,size_t subject_dn_length);

typedef bool (*hasn1_x509_general_name_callback_t)(void *usr,uint8_t type,const uint8_t *value,size_t value_length);

typedef struct
{
    bool has_distribution_point;
    const uint8_t *distribution_point;
    size_t distribution_point_length;
    bool only_contains_user_certs;
    bool only_contains_ca_certs;
    bool only_some_reasons;
    uint16_t reasons;
    bool indirect_crl;
    bool only_contains_attribute_certs;
}   hasn1_x509_issuing_distribution_point_t;

/** \brief 解析IssuingDistributionPoint扩展值 */
bool hasn1_x509_issuing_distribution_point_parse(const uint8_t *der,size_t der_length,hasn1_x509_issuing_distribution_point_t *idp);

/** \brief 遍历IssuingDistributionPoint中的DistributionPointName */
bool hasn1_x509_issuing_distribution_point_names_parse(const hasn1_x509_issuing_distribution_point_t *idp,hasn1_x509_general_name_callback_t callback,void *usr);

typedef struct
{
    hasn1_x509_slice_t tbs_cert_list;
    hasn1_x509_slice_t signature_algorithm;
    hasn1_x509_slice_t signature;
    hasn1_x509_slice_t issuer;
    hasn1_x509_time_t this_update;
    bool has_next_update;
    hasn1_x509_time_t next_update;
    bool has_crl_number;
    size_t crl_number;
    bool is_delta;
    bool has_delta_crl_indicator;
    size_t base_crl_number;
    bool has_issuing_distribution_point;
    hasn1_x509_issuing_distribution_point_t issuing_distribution_point;
}   hasn1_x509_crl_t;

/** \brief 解析CRL
 *
 * \param der const uint8_t* CRL DER
 * \param der_length size_t CRL DER长度
 * \param crl hasn1_x509_crl_t* CRL输出
 * \return bool 是否成功
 */
bool hasn1_x509_crl_parse(const uint8_t *der,size_t der_length,hasn1_x509_crl_t *crl);

/** \brief CRL条目状态
 */
typedef enum
{
    HASN1_X509_CRL_ENTRY_NOT_LISTED     = 0,    /**< 未列出 */
    HASN1_X509_CRL_ENTRY_REVOKED        = 1,    /**< 已吊销 */
    HASN1_X509_CRL_ENTRY_REMOVED        = 2     /**< removeFromCRL移除 */
}   hasn1_x509_crl_entry_status_t;

/** \brief 查询序列号在CRL中的条目状态
 *
 * \param der const uint8_t* CRL DER
 * \param der_length size_t CRL DER长度
 * \param serial const uint8_t* 证书序列号,大端模式
 * \param serial_length size_t 序列号长度
 * \param status hasn1_x509_crl_entry_status_t* 条目状态
 * \return bool 是否成功
 */
bool hasn1_x509_crl_entry_status(const uint8_t *der,size_t der_length,const uint8_t *serial,size_t serial_length,hasn1_x509_crl_entry_status_t *status);

/** \brief 判断序列号是否在CRL中
 *
 * \param der const uint8_t* CRL DER
 * \param der_length size_t CRL DER长度
 * \param serial const uint8_t* 证书序列号,大端模式
 * \param serial_length size_t 序列号长度
 * \param revoked bool* 是否已吊销
 * \return bool 是否成功
 */
bool hasn1_x509_crl_is_revoked(const uint8_t *der,size_t der_length,const uint8_t *serial,size_t serial_length,bool *revoked);

typedef enum
{
    HASN1_X509_OCSP_STATUS_GOOD      = 0,
    HASN1_X509_OCSP_STATUS_REVOKED   = 1,
    HASN1_X509_OCSP_STATUS_UNKNOWN   = 2
}   hasn1_x509_ocsp_cert_status_t;


typedef struct
{
    hasn1_x509_slice_t tbs_response_data;
    hasn1_x509_slice_t signature_algorithm;
    hasn1_x509_slice_t signature;
}   hasn1_x509_ocsp_basic_response_t;

typedef struct
{
    hasn1_x509_slice_t hash_algorithm;
    hasn1_x509_slice_t issuer_name_hash;
    hasn1_x509_slice_t issuer_key_hash;
    const uint8_t *serial;
    size_t serial_length;
    hasn1_x509_ocsp_cert_status_t status;
    hasn1_x509_time_t this_update;
    bool has_next_update;
    hasn1_x509_time_t next_update;
}   hasn1_x509_ocsp_single_response_t;

typedef bool (*hasn1_x509_policy_callback_t)(void *usr,const uint8_t *oid,size_t oid_length);
typedef bool (*hasn1_x509_policy_mapping_callback_t)(void *usr,const uint8_t *issuer_oid,size_t issuer_oid_length,const uint8_t *subject_oid,size_t subject_oid_length);

typedef bool (*hasn1_x509_aia_callback_t)(void *usr,const uint8_t *method_oid,size_t method_oid_length,uint8_t type,const uint8_t *value,size_t value_length);

/** \brief 解析CRL Distribution Points
 */
bool hasn1_x509_crl_distribution_points_parse(const uint8_t *der,size_t der_length,hasn1_x509_general_name_callback_t callback,void *usr);

/** \brief 解析AuthorityInfoAccess
 */
bool hasn1_x509_authority_info_access_parse(const uint8_t *der,size_t der_length,hasn1_x509_aia_callback_t callback,void *usr);

/** \brief 解析AuthorityKeyIdentifier
 */
bool hasn1_x509_authority_key_identifier_parse(const uint8_t *der,size_t der_length,const uint8_t **key_identifier,size_t *key_identifier_length);

/** \brief 解析SubjectKeyIdentifier
 */
bool hasn1_x509_subject_key_identifier_parse(const uint8_t *der,size_t der_length,const uint8_t **key_identifier,size_t *key_identifier_length);

typedef bool (*hasn1_x509_policy_qualifier_callback_t)(void *usr,const uint8_t *policy_oid,size_t policy_oid_length,const uint8_t *qualifier_oid,size_t qualifier_oid_length,const uint8_t *qualifier_value,size_t qualifier_value_length);

/** \brief 解析CertificatePolicies及其Qualifier
 */
bool hasn1_x509_certificate_policies_parse_ex(const uint8_t *der,size_t der_length,hasn1_x509_policy_qualifier_callback_t callback,void *usr);

/** \brief 解析CertificatePolicies
 */
bool hasn1_x509_certificate_policies_parse(const uint8_t *der,size_t der_length,hasn1_x509_policy_callback_t callback,void *usr);

/** \brief 解析PolicyMappings
 */
bool hasn1_x509_policy_mappings_parse(const uint8_t *der,size_t der_length,hasn1_x509_policy_mapping_callback_t callback,void *usr);

/** \brief 解析PolicyConstraints
 */
bool hasn1_x509_policy_constraints_parse(const uint8_t *der,size_t der_length,bool *has_require_explicit_policy,size_t *require_explicit_policy,bool *has_inhibit_policy_mapping,size_t *inhibit_policy_mapping);

/** \brief 解析InhibitAnyPolicy
 */
bool hasn1_x509_inhibit_any_policy_parse(const uint8_t *der,size_t der_length,size_t *skip_certs);

typedef bool (*hasn1_x509_certificate_callback_t)(void *usr,const uint8_t *der,size_t der_length);

/** \brief 解析OCSP响应内嵌证书
 */
bool hasn1_x509_ocsp_certificates_parse(const uint8_t *response,size_t response_length,hasn1_x509_certificate_callback_t callback,void *usr);

/** \brief 解析BasicOCSPResponse
 *
 * \param response const uint8_t* OCSPResponse DER
 * \param response_length size_t 长度
 * \param basic hasn1_x509_ocsp_basic_response_t* 基础响应
 * \return bool 是否成功
 */
bool hasn1_x509_ocsp_basic_response_parse(const uint8_t *response,size_t response_length,hasn1_x509_ocsp_basic_response_t *basic);

/** \brief 查找指定序列号的OCSP单项响应
 *
 * \param response const uint8_t* OCSPResponse DER
 * \param response_length size_t 长度
 * \param serial const uint8_t* 序列号,大端模式
 * \param serial_length size_t 序列号长度
 * \param single hasn1_x509_ocsp_single_response_t* 单项响应
 * \return bool 是否找到
 */
bool hasn1_x509_ocsp_response_find(const uint8_t *response,size_t response_length,const uint8_t *serial,size_t serial_length,hasn1_x509_ocsp_single_response_t *single);

/** \brief 解析OCSP响应状态
 *
 * \param response const uint8_t* OCSPResponse DER
 * \param response_length size_t 长度
 * \param status hasn1_x509_ocsp_cert_status_t* 证书状态
 * \param serial const uint8_t* 证书序列号,大端模式
 * \param serial_length size_t 序列号长度
 * \return bool 是否成功
 */
bool hasn1_x509_ocsp_cert_status(const uint8_t *response,size_t response_length,const uint8_t *serial,size_t serial_length,hasn1_x509_ocsp_cert_status_t *status);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HASN1_X509_H__
