/***************************************************************
 * Name:      hpbkdf1.h
 * Purpose:   声明PBKDF1接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPBKDF1_H__
#define __HPBKDF1_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HPBKDF1_MAX_ITERATIONS
#define HPBKDF1_MAX_ITERATIONS 10000000u
#endif

/** \brief PBKDF1摘要(PKCS#5)
 */
typedef enum hpbkdf1_hash
{
    HPBKDF1_HASH_MD5    =   1,  /**< MD5 */
    HPBKDF1_HASH_SHA1   =   2   /**< SHA-1 */
} hpbkdf1_hash_t;

/** \brief PBKDF1计算(PKCS#5)
 *
 * T(1)=Hash(password||salt),T(i)=Hash(T(i-1)),输出T(iterations)的前output_length字节。
 * output_length不得超过摘要长度。
 *
 * \param hash hpbkdf1_hash_t 摘要
 * \param password const uint8_t* 口令
 * \param password_length size_t 口令长度
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param iterations uint32_t 迭代次数,范围1~HPBKDF1_MAX_ITERATIONS
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hpbkdf1(hpbkdf1_hash_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPBKDF1_H__
