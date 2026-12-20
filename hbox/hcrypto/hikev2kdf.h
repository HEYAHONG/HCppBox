/***************************************************************
 * Name:      hikev2kdf.h
 * Purpose:   声明IKEv2 KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HIKEV2KDF_H__
#define __HIKEV2KDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HIKEV2KDF_MAX_DKM_LENGTH
#define HIKEV2KDF_MAX_DKM_LENGTH 2048u
#endif

#ifndef HIKEV2KDF_MAX_NONCE_LENGTH
#define HIKEV2KDF_MAX_NONCE_LENGTH 2048u
#endif

/** \brief IKEv2 KDF模式(RFC 7296)
 */
typedef enum hikev2kdf_mode
{
    HIKEV2KDF_MODE_GEN      =   0,  /**< SKEYSEED = HMAC(Ni||Nr, g^ir) */
    HIKEV2KDF_MODE_DKM      =   1,  /**< 派生密钥材料 */
    HIKEV2KDF_MODE_REKEY    =   2   /**< SKEYSEED = HMAC(SK_d, g^ir||Ni||Nr) */
} hikev2kdf_mode_t;

/** \brief IKEv2 KDF(RFC 7296 第2.14节)
 *
 * GEN模式要求secret非空且output_length等于摘要长度。
 * REKEY模式要求secret与key(SK_d)均非空,key长度与output_length均等于摘要长度。
 * DKM模式分为两种:
 *   spii与spir均非空且secret为空时,key为SKEYSEED,派生
 *     HMAC(SKEYSEED,Ni||Nr||SPIi||SPIr||Counter);
 *   spii与spir均为空时,key为SK_d,secret可选,派生
 *     HMAC(SK_d,[g^ir||]Ni||Nr||Counter),用于Child_SA或Child_DH。
 * DKM的Counter为单字节,从1开始。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param mode hikev2kdf_mode_t 模式
 * \param ni const uint8_t* 发起方Nonce
 * \param ni_length size_t Ni长度,必须大于0
 * \param nr const uint8_t* 响应方Nonce
 * \param nr_length size_t Nr长度,必须大于0
 * \param secret const uint8_t* 共享秘密g^ir
 * \param secret_length size_t g^ir长度,GEN/REKEY必须为28~1024
 * \param key const uint8_t* SKEYSEED或SK_d
 * \param key_length size_t 密钥长度
 * \param spii const uint8_t* 发起方SPI
 * \param spii_length size_t SPIi长度
 * \param spir const uint8_t* 响应方SPI
 * \param spir_length size_t SPIr长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hikev2kdf(hhkdf_hash_t hash,hikev2kdf_mode_t mode,const uint8_t *ni,size_t ni_length,const uint8_t *nr,size_t nr_length,const uint8_t *secret,size_t secret_length,const uint8_t *key,size_t key_length,const uint8_t *spii,size_t spii_length,const uint8_t *spir,size_t spir_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HIKEV2KDF_H__
