/***************************************************************
 * Name:      hx509_ocsp.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_OCSP_H__
#define __HX509_OCSP_H__
#include "hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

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

/** \brief 使用OCSP响应检查证书状态(指定验证时间)
 *
 * validation_time为0时使用当前时间。
 */
bool hx509_certificate_check_ocsp_at(const uint8_t *cert_der,size_t cert_length,const uint8_t *issuer_der,size_t issuer_length,const uint8_t *ocsp_der,size_t ocsp_length,int64_t validation_time,hx509_ocsp_cert_status_t *status);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_OCSP_H__
