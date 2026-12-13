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
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HPRF_MAX_OUTPUT_LENGTH
#define HPRF_MAX_OUTPUT_LENGTH (64u*1024u)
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

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPRF_H__
