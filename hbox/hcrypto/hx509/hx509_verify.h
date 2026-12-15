/***************************************************************
 * Name:      hx509_verify.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_VERIFY_H__
#define __HX509_VERIFY_H__
#include "hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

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

/** \brief 使用证书自身公钥验证签名(自签名证书)
 *
 * \param cert_der const uint8_t* 证书DER
 * \param cert_length size_t      证书DER长度
 * \return bool 是否验证通过
 */
bool hx509_certificate_verify_self(const uint8_t *cert_der,size_t cert_length);

/** \brief 使用SubjectPublicKeyInfo验证原始签名
 *
 * \param spki const uint8_t* SubjectPublicKeyInfo DER
 * \param spki_length size_t SPKI长度
 * \param signature_algorithm const uint8_t* 签名AlgorithmIdentifier DER
 * \param signature_algorithm_length size_t 签名算法长度
 * \param signature const uint8_t* 签名
 * \param signature_length size_t 签名长度
 * \param message const uint8_t* 被签名数据
 * \param message_length size_t 被签名数据长度
 * \return bool 是否验证通过
 */
bool hx509_public_key_verify(const uint8_t *spki,size_t spki_length,const uint8_t *signature_algorithm,size_t signature_algorithm_length,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length);

/** \brief 解析RSA-PSS AlgorithmIdentifier参数
 *
 * 可用于解析证书SPKI中的id-RSASSA-PSS参数。
 * 参数缺省时has_parameters为false，并返回SHA1/20的DER默认值。
 * 参数按DER严格校验：拒绝尾部数据、重复/乱序字段、显式编码默认值、
 * 负数/非最小编码整数、非NULL摘要参数及非法MGF1参数。
 *
 * \param algorithm const uint8_t* AlgorithmIdentifier DER
 * \param algorithm_length size_t AlgorithmIdentifier长度
 * \param params hx509_pss_parameters_t* 输出参数
 * \return bool 是否为RSA-PSS且解析成功
 */
bool hx509_pss_parameters_parse(const uint8_t *algorithm,size_t algorithm_length,hx509_pss_parameters_t *params);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_VERIFY_H__
