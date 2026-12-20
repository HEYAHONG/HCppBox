/***************************************************************
 * Name:      hkdf.h
 * Purpose:   声明HKDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHKDF_H__
#define __HHKDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HHKDF_MAX_HASH_LENGTH
#define HHKDF_MAX_HASH_LENGTH 64
#endif

#ifndef HHKDF_MAX_OUTPUT_LENGTH
#define HHKDF_MAX_OUTPUT_LENGTH (255u*HHKDF_MAX_HASH_LENGTH)
#endif

/*
 * KDF使用的摘要。HKDF、KBKDF、SSKDF、X963KDF、X942KDF、SSHKDF、IKEv2KDF、
 * SNMPKDF与HMAC-DRBG共用此枚举。
 */
typedef enum hhkdf_hash
{
    HHKDF_HASH_SHA256   =   1,  /**< SHA-256 */
    HHKDF_HASH_SHA384   =   2,  /**< SHA-384 */
    HHKDF_HASH_SHA512   =   3,  /**< SHA-512 */
    HHKDF_HASH_SHA1     =   4,  /**< SHA-1 */
    HHKDF_HASH_SHA224   =   5   /**< SHA-224 */
} hhkdf_hash_t;

/** \brief 获取摘要长度
 *
 * \param hash hhkdf_hash_t 摘要
 * \return size_t 摘要长度,摘要无效时返回0
 */
size_t hhkdf_hash_length(hhkdf_hash_t hash);

/** \brief HKDF-Extract(RFC 5869)
 *
 * salt为空(NULL且长度为0)时按RFC 5869使用HashLen个零字节。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param ikm const uint8_t* 输入密钥材料
 * \param ikm_length size_t 输入密钥材料长度
 * \param prk uint8_t* 输出PRK,长度必须等于摘要长度
 * \param prk_length size_t PRK长度
 * \return int 0=成功,-1=参数错误
 */
int hhkdf_extract(hhkdf_hash_t hash,const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,uint8_t *prk,size_t prk_length);

/** \brief HKDF-Expand(RFC 5869)
 *
 * \param hash hhkdf_hash_t 摘要
 * \param prk const uint8_t* PRK
 * \param prk_length size_t PRK长度,必须等于摘要长度
 * \param info const uint8_t* 上下文信息
 * \param info_length size_t 上下文信息长度
 * \param okm uint8_t* 输出密钥材料
 * \param okm_length size_t 输出长度,最大为255*HashLen
 * \return int 0=成功,-1=参数错误
 */
int hhkdf_expand(hhkdf_hash_t hash,const uint8_t *prk,size_t prk_length,const uint8_t *info,size_t info_length,uint8_t *okm,size_t okm_length);

/** \brief HKDF一次性计算(RFC 5869)
 *
 * 先Extract再Expand。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param ikm const uint8_t* 输入密钥材料
 * \param ikm_length size_t 输入密钥材料长度
 * \param info const uint8_t* 上下文信息
 * \param info_length size_t 上下文信息长度
 * \param okm uint8_t* 输出密钥材料
 * \param okm_length size_t 输出长度,最大为255*HashLen
 * \return int 0=成功,-1=参数错误
 */
int hhkdf(hhkdf_hash_t hash,const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,const uint8_t *info,size_t info_length,uint8_t *okm,size_t okm_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHKDF_H__
