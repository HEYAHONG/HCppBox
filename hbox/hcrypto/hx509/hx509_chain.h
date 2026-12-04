/***************************************************************
 * Name:      hx509_chain.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_CHAIN_H__
#define __HX509_CHAIN_H__
#include "hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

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

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_CHAIN_H__
