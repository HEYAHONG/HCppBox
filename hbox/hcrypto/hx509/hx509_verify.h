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

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_VERIFY_H__
