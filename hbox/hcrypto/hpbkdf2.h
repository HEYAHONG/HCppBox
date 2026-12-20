/***************************************************************
 * Name:      hpbkdf2.h
 * Purpose:   声明PBKDF2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPBKDF2_H__
#define __HPBKDF2_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HPBKDF2_MAX_ITERATIONS
#define HPBKDF2_MAX_ITERATIONS 10000000u
#endif

#ifndef HPBKDF2_MAX_SALT_LENGTH
#define HPBKDF2_MAX_SALT_LENGTH 1024u
#endif

#ifndef HPBKDF2_MAX_OUTPUT_LENGTH
#define HPBKDF2_MAX_OUTPUT_LENGTH (1024u*1024u)
#endif

/** \brief PBKDF2伪随机函数(RFC 8018)
 */
typedef enum hpbkdf2_hash
{
    HPBKDF2_HASH_SHA1   =   1,  /**< HMAC-SHA1 */
    HPBKDF2_HASH_SHA224 =   2,  /**< HMAC-SHA224 */
    HPBKDF2_HASH_SHA256 =   3,  /**< HMAC-SHA256 */
    HPBKDF2_HASH_SHA384 =   4,  /**< HMAC-SHA384 */
    HPBKDF2_HASH_SHA512 =   5,  /**< HMAC-SHA512 */
    HPBKDF2_HASH_SHA3_224 = 6,  /**< HMAC-SHA3-224 */
    HPBKDF2_HASH_SHA3_256 = 7,  /**< HMAC-SHA3-256 */
    HPBKDF2_HASH_SHA3_384 = 8,  /**< HMAC-SHA3-384 */
    HPBKDF2_HASH_SHA3_512 = 9   /**< HMAC-SHA3-512 */
} hpbkdf2_hash_t;

/** \brief 获取PBKDF2摘要长度
 *
 * \param hash hpbkdf2_hash_t 伪随机函数
 * \return size_t HMAC输出长度,参数无效时返回0
 */
size_t hpbkdf2_hash_length(hpbkdf2_hash_t hash);

/** \brief PBKDF2计算(RFC 8018)
 *
 * DK = T(1)||T(2)||...||T(n),T(i)=U(1)^...^U(iterations),
 * U(1)=PRF(password,salt||INT(i)),U(j)=PRF(password,U(j-1))。
 *
 * \param hash hpbkdf2_hash_t 伪随机函数
 * \param password const uint8_t* 口令,password_length为0时可为NULL
 * \param password_length size_t 口令长度
 * \param salt const uint8_t* 盐,salt_length为0时可为NULL
 * \param salt_length size_t 盐长度,最大为HPBKDF2_MAX_SALT_LENGTH
 * \param iterations uint32_t 迭代次数,范围1~HPBKDF2_MAX_ITERATIONS
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,范围1~HPBKDF2_MAX_OUTPUT_LENGTH
 * \return int 0=成功,-1=参数错误
 */
int hpbkdf2(hpbkdf2_hash_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPBKDF2_H__
