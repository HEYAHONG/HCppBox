/***************************************************************
 * Name:      hhmacdrbg_kdf.h
 * Purpose:   声明HMAC-DRBG KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHMACDRBG_KDF_H__
#define __HHMACDRBG_KDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HHMACDRBG_KDF_MAX_OUTPUT_LENGTH
#define HHMACDRBG_KDF_MAX_OUTPUT_LENGTH (1024u*1024u)
#endif

/** \brief HMAC-DRBG KDF(SP 800-90A)
 *
 * 以entropy、nonce与可选的personalization实例化HMAC_DRBG,
 * 然后产生output_length字节输出。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param entropy const uint8_t* 熵输入
 * \param entropy_length size_t 熵输入长度,必须大于0
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度,必须大于0
 * \param personalization const uint8_t* 个性化字符串,可为NULL
 * \param personalization_length size_t 个性化字符串长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hhmacdrbg_kdf(hhkdf_hash_t hash,const uint8_t *entropy,size_t entropy_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *personalization,size_t personalization_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHMACDRBG_KDF_H__
