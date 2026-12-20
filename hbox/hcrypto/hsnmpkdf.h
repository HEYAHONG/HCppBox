/***************************************************************
 * Name:      hsnmpkdf.h
 * Purpose:   声明SNMP KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSNMPKDF_H__
#define __HSNMPKDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HSNMPKDF_MAX_PASSWORD_LENGTH
#define HSNMPKDF_MAX_PASSWORD_LENGTH (1024u*1024u)
#endif

#ifndef HSNMPKDF_MIN_PASSWORD_LENGTH
#define HSNMPKDF_MIN_PASSWORD_LENGTH 8u
#endif

/** \brief SNMP KDF(RFC 3414附录A.2.2)
 *
 * 先将口令重复扩展到1048576字节并Hash得到Derived_password,
 * 再计算Hash(Derived_password||snmpEngineID||Derived_password)。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param engine_id const uint8_t* snmpEngineID
 * \param engine_id_length size_t snmpEngineID长度,必须大于0
 * \param password const uint8_t* 口令
 * \param password_length size_t 口令长度,范围为8~1048576
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,必须等于摘要长度
 * \return int 0=成功,-1=参数错误
 */
int hsnmpkdf(hhkdf_hash_t hash,const uint8_t *engine_id,size_t engine_id_length,const uint8_t *password,size_t password_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSNMPKDF_H__
