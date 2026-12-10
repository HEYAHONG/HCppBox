/***************************************************************
 * Name:      hx509_policy.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_POLICY_H__
#define __HX509_POLICY_H__
#include "hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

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

/** \brief 在指定时间使用Base CRL与Delta CRL检查证书
 */
bool hx509_certificate_check_crl_delta_at(const uint8_t *cert_der,size_t cert_length,const uint8_t *base_crl_der,size_t base_crl_length,const uint8_t *delta_crl_der,size_t delta_crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,int64_t unix_time,bool *revoked);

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

/** \brief 在指定时间检查CRL
 *
 * thisUpdate晚于指定时间或nextUpdate早于指定时间时返回false。
 */
bool hx509_certificate_check_crl_at(const uint8_t *cert_der,size_t cert_length,const uint8_t *crl_der,size_t crl_length,const uint8_t *issuer_spki,size_t issuer_spki_length,int64_t unix_time,bool *revoked);

/** \brief 遍历证书CertificatePolicies与PolicyQualifierInfo
 */
bool hx509_certificate_policy_qualifiers_get(const uint8_t *cert_der,size_t cert_length,hx509_policy_qualifier_callback_t callback,void *usr);

/** \brief 获取证书CRL Distribution Points中的URI
 */
bool hx509_certificate_crl_distribution_points_get(const uint8_t *cert_der,size_t cert_length,hx509_uri_callback_t callback,void *usr);

/** \brief 获取证书AIA中的OCSP URI
 */
bool hx509_certificate_ocsp_responder_uris_get(const uint8_t *cert_der,size_t cert_length,hx509_uri_callback_t callback,void *usr);

/** \brief 证书策略检查
 *
 * 检查有效期、BasicConstraints与KeyUsage。
 */
bool hx509_certificate_check_policy(const uint8_t *cert_der,size_t cert_length,int64_t unix_time,bool require_ca,uint16_t required_key_usage);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_POLICY_H__
