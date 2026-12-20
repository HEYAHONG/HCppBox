/***************************************************************
 * Name:      hsrtpkdf.h
 * Purpose:   声明SRTP KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSRTPKDF_H__
#define __HSRTPKDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HSRTPKDF_MIN_SALT_LENGTH
#define HSRTPKDF_MIN_SALT_LENGTH 14u
#endif

/** \brief SRTP KDF使用的加密算法
 */
typedef enum hsrtpkdf_cipher
{
    HSRTPKDF_CIPHER_AES128_CTR  =   1,  /**< AES-128-CTR */
    HSRTPKDF_CIPHER_AES192_CTR  =   2,  /**< AES-192-CTR */
    HSRTPKDF_CIPHER_AES256_CTR  =   3   /**< AES-256-CTR */
} hsrtpkdf_cipher_t;

/** \brief SRTP KDF(RFC 3711第4.3.3节)
 *
 * key_id = label || (index DIV kdr),使用主密钥与主盐生成AES-CTR密钥流。
 * label 0/3/6输出加密密钥,1/4输出20字节认证密钥,2/5/7输出14字节盐。
 * kdr为0时不使用index;kdr非0时必须为不超过2^24的2的幂。
 *
 * \param cipher hsrtpkdf_cipher_t 加密算法
 * \param label uint32_t 标签,范围0~7
 * \param kdr uint32_t 密钥派生速率,0或2的幂
 * \param key const uint8_t* 主密钥
 * \param key_length size_t 主密钥长度,必须等于算法密钥长度
 * \param salt const uint8_t* 主盐
 * \param salt_length size_t 主盐长度,至少14
 * \param index const uint8_t* RTP/RTCP索引
 * \param index_length size_t 索引长度,kdr非0时必须至少6(SRTP)或4(SRTCP)
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,必须等于标签对应长度
 * \return int 0=成功,-1=参数错误
 */
int hsrtpkdf(hsrtpkdf_cipher_t cipher,uint32_t label,uint32_t kdr,const uint8_t *key,size_t key_length,const uint8_t *salt,size_t salt_length,const uint8_t *index,size_t index_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSRTPKDF_H__
