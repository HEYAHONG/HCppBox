/***************************************************************
 * Name:      hx963kdf.h
 * Purpose:   声明X963KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX963KDF_H__
#define __HX963KDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HX963KDF_MAX_OUTPUT_LENGTH
#define HX963KDF_MAX_OUTPUT_LENGTH (1024u*1024u)
#endif

/** \brief ANSI X9.63 KDF
 *
 * 每个输出块为Hash(Z||Counter||SharedInfo),Z为共享秘密,Counter为大端32位。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param secret const uint8_t* 共享秘密Z
 * \param secret_length size_t 共享秘密长度
 * \param info const uint8_t* SharedInfo
 * \param info_length size_t SharedInfo长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hx963kdf(hhkdf_hash_t hash,const uint8_t *secret,size_t secret_length,const uint8_t *info,size_t info_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX963KDF_H__
