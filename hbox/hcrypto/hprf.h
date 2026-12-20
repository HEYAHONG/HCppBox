/***************************************************************
 * Name:      hprf.h
 * Purpose:   声明TLS PRF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPRF_H__
#define __HPRF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HPRF_MAX_OUTPUT_LENGTH
#define HPRF_MAX_OUTPUT_LENGTH (64u*1024u)
#endif

#ifndef HPRF_TLS13_MAX_CONTEXT_LENGTH
#define HPRF_TLS13_MAX_CONTEXT_LENGTH 255u
#endif

#ifndef HPRF_TLS13_MAX_LABEL_LENGTH
#define HPRF_TLS13_MAX_LABEL_LENGTH 249u
#endif

/*
 * TLS1.2 PRF使用的摘要。TLS1.0/1.1 PRF固定使用MD5-SHA1。
 */
typedef enum hprf_hash
{
    HPRF_HASH_SHA256    =   1,  /**< SHA-256 */
    HPRF_HASH_SHA384    =   2   /**< SHA-384 */
} hprf_hash_t;

/** \brief TLS1.0/1.1 PRF
 *
 * P_MD5(S1,label||seed1||seed2) xor P_SHA1(S2,label||seed1||seed2),
 * 其中S1为secret前ceil(len/2)字节,S2为secret后ceil(len/2)字节。
 *
 * \param secret const uint8_t* 密钥
 * \param secret_length size_t 密钥长度
 * \param label const char* 标签
 * \param seed1 const uint8_t* 随机数1
 * \param seed1_length size_t 随机数1长度
 * \param seed2 const uint8_t* 随机数2
 * \param seed2_length size_t 随机数2长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,最大为HPRF_MAX_OUTPUT_LENGTH
 * \return int 0=成功,-1=参数错误
 */
int hprf_tls1_prf(const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *seed1,size_t seed1_length,const uint8_t *seed2,size_t seed2_length,uint8_t *output,size_t output_length);

/** \brief TLS1.2 PRF
 *
 * P_hash(secret,label||seed1||seed2),摘要为SHA-256或SHA-384。
 *
 * \param hash hprf_hash_t 摘要
 * \param secret const uint8_t* 密钥
 * \param secret_length size_t 密钥长度
 * \param label const char* 标签
 * \param seed1 const uint8_t* 随机数1
 * \param seed1_length size_t 随机数1长度
 * \param seed2 const uint8_t* 随机数2
 * \param seed2_length size_t 随机数2长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,最大为HPRF_MAX_OUTPUT_LENGTH
 * \return int 0=成功,-1=参数错误
 */
int hprf_tls12_prf(hprf_hash_t hash,const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *seed1,size_t seed1_length,const uint8_t *seed2,size_t seed2_length,uint8_t *output,size_t output_length);

/** \brief 获取TLS1.3 KDF摘要长度
 *
 * \param hash hprf_hash_t 摘要,支持SHA-256/SHA-384
 * \return size_t 摘要长度,摘要无效时返回0
 */
size_t hprf_tls13_hash_length(hprf_hash_t hash);

/** \brief TLS1.3 HKDF-Extract(RFC 8446)
 *
 * salt为空(NULL且长度为0)时使用HashLen个零字节。
 *
 * \param hash hprf_hash_t 摘要,支持SHA-256/SHA-384
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param ikm const uint8_t* 输入密钥材料
 * \param ikm_length size_t 输入密钥材料长度
 * \param prk uint8_t* 输出PRK,长度必须等于摘要长度
 * \param prk_length size_t PRK长度
 * \return int 0=成功,-1=参数错误
 */
int hprf_tls13_extract(hprf_hash_t hash,const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,uint8_t *prk,size_t prk_length);

/** \brief TLS1.3 HKDF-Expand-Label(RFC 8446)
 *
 * 按HkdfLabel结构拼接length、"tls13 "前缀与label、context,再执行HKDF-Expand。
 * label为非空C字符串,长度不超过HPRF_TLS13_MAX_LABEL_LENGTH。
 *
 * \param hash hprf_hash_t 摘要,支持SHA-256/SHA-384
 * \param secret const uint8_t* PRK,长度必须等于摘要长度
 * \param secret_length size_t PRK长度
 * \param label const char* 标签
 * \param context const uint8_t* 上下文
 * \param context_length size_t 上下文长度,不超过HPRF_TLS13_MAX_CONTEXT_LENGTH
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,不超过255*HashLen
 * \return int 0=成功,-1=参数错误
 */
int hprf_tls13_expand_label(hprf_hash_t hash,const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *context,size_t context_length,uint8_t *output,size_t output_length);

/** \brief TLS1.3 HKDF-Expand-Label(RFC 8446,显式标签长度)
 *
 * 与hprf_tls13_expand_label相同,但标签不要求以NUL结尾。
 *
 * \param hash hprf_hash_t 摘要,支持SHA-256/SHA-384
 * \param secret const uint8_t* PRK,长度必须等于摘要长度
 * \param secret_length size_t PRK长度
 * \param label const uint8_t* 标签
 * \param label_length size_t 标签长度,范围1~HPRF_TLS13_MAX_LABEL_LENGTH
 * \param context const uint8_t* 上下文
 * \param context_length size_t 上下文长度,不超过HPRF_TLS13_MAX_CONTEXT_LENGTH
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,不超过255*HashLen
 * \return int 0=成功,-1=参数错误
 */
int hprf_tls13_expand_label_ex(hprf_hash_t hash,const uint8_t *secret,size_t secret_length,const uint8_t *label,size_t label_length,const uint8_t *context,size_t context_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPRF_H__
