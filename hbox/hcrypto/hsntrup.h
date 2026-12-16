/***************************************************************
 * Name:      hsntrup.h
 * Purpose:   声明Streamlined NTRU Prime接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * Streamlined NTRU Prime实现遵循NTRU Prime标准参考实现,
 * 支持sntrup761与sntrup857参数集。
 **************************************************************/
#ifndef __HSNTRUP_H__
#define __HSNTRUP_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HSNTRUP_761_PUBLIC_KEY_BYTES   1158
#define HSNTRUP_761_SECRET_KEY_BYTES   1763
#define HSNTRUP_761_CIPHERTEXT_BYTES   1039
#define HSNTRUP_761_SHARED_SECRET_BYTES 32
#define HSNTRUP_761_KEYPAIR_COINS_BYTES 48
#define HSNTRUP_761_ENCAPS_COINS_BYTES  48

#define HSNTRUP_857_PUBLIC_KEY_BYTES   1322
#define HSNTRUP_857_SECRET_KEY_BYTES   1999
#define HSNTRUP_857_CIPHERTEXT_BYTES   1184
#define HSNTRUP_857_SHARED_SECRET_BYTES 32
#define HSNTRUP_857_KEYPAIR_COINS_BYTES 48
#define HSNTRUP_857_ENCAPS_COINS_BYTES  48

/** \brief Streamlined NTRU Prime参数集 */
typedef enum hsntrup_algorithm
{
    HSNTRUP_761 = 0,
    HSNTRUP_857
} hsntrup_algorithm_t;

/** \brief 获取公钥长度
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \return size_t 公钥长度,算法无效时返回0
 */
size_t hsntrup_public_key_size(hsntrup_algorithm_t algorithm);

/** \brief 获取私钥长度
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \return size_t 私钥长度,算法无效时返回0
 */
size_t hsntrup_secret_key_size(hsntrup_algorithm_t algorithm);

/** \brief 获取密文长度
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \return size_t 密文长度,算法无效时返回0
 */
size_t hsntrup_ciphertext_size(hsntrup_algorithm_t algorithm);

/** \brief 获取共享密钥长度
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \return size_t 共享密钥长度,算法无效时返回0
 */
size_t hsntrup_shared_secret_size(hsntrup_algorithm_t algorithm);

/** \brief 获取密钥生成确定性随机种子长度
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \return size_t 随机种子长度(AES-256 CTR-DRBG种子),算法无效时返回0
 */
size_t hsntrup_keypair_coins_size(hsntrup_algorithm_t algorithm);

/** \brief 获取封装确定性随机种子长度
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \return size_t 随机种子长度(AES-256 CTR-DRBG种子),算法无效时返回0
 */
size_t hsntrup_encaps_coins_size(hsntrup_algorithm_t algorithm);

/** \brief 生成Streamlined NTRU Prime密钥对
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \param public_key uint8_t* 公钥(hsntrup_public_key_size)
 * \param secret_key uint8_t* 私钥(hsntrup_secret_key_size)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hsntrup_keypair(hsntrup_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key);

/** \brief 确定性生成Streamlined NTRU Prime密钥对
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param coins const uint8_t* 随机种子(hsntrup_keypair_coins_size)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hsntrup_keypair_derand(hsntrup_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins);

/** \brief Streamlined NTRU Prime封装
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \param ciphertext uint8_t* 密文(hsntrup_ciphertext_size)
 * \param shared_secret uint8_t* 共享密钥(hsntrup_shared_secret_size)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hsntrup_encaps(hsntrup_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key);

/** \brief 确定性Streamlined NTRU Prime封装
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \param ciphertext uint8_t* 密文
 * \param shared_secret uint8_t* 共享密钥
 * \param public_key const uint8_t* 公钥
 * \param coins const uint8_t* 随机种子(hsntrup_encaps_coins_size)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hsntrup_encaps_derand(hsntrup_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins);

/** \brief Streamlined NTRU Prime解封装
 *
 * 密文被篡改时按标准隐式拒绝,返回成功但共享密钥不同。
 *
 * \param algorithm hsntrup_algorithm_t 算法
 * \param shared_secret uint8_t* 共享密钥
 * \param ciphertext const uint8_t* 密文
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hsntrup_decaps(hsntrup_algorithm_t algorithm,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key);

#ifdef __cplusplus
}
#endif

#endif // __HSNTRUP_H__
