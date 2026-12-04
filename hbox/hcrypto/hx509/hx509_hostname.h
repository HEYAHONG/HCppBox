/***************************************************************
 * Name:      hx509_hostname.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_HOSTNAME_H__
#define __HX509_HOSTNAME_H__
#include "hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 检查证书是否匹配主机名
 *
 * 支持SAN dNSName通配符与IPv4/IPv6地址。
 */
bool hx509_certificate_match_hostname(const uint8_t *cert_der,size_t cert_length,const char *hostname);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_HOSTNAME_H__
