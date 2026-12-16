/***************************************************************
 * Name:      hfrodokem.h
 * Purpose:   声明FrodoKEM接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * FrodoKEM实现遵循FrodoKEM标准参考实现(Standard FrodoKEM),
 * 支持FrodoKEM-640/976/1344的AES与SHAKE参数集。
 **************************************************************/
#ifndef __HFRODOKEM_H__
#define __HFRODOKEM_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HFRODOKEM_640_PUBLIC_KEY_BYTES   9616
#define HFRODOKEM_640_SECRET_KEY_BYTES   19888
#define HFRODOKEM_640_CIPHERTEXT_BYTES   9752
#define HFRODOKEM_640_SHARED_SECRET_BYTES 16
#define HFRODOKEM_640_KEYPAIR_COINS_BYTES 64
#define HFRODOKEM_640_ENCAPS_COINS_BYTES  48

#define HFRODOKEM_976_PUBLIC_KEY_BYTES   15632
#define HFRODOKEM_976_SECRET_KEY_BYTES   31296
#define HFRODOKEM_976_CIPHERTEXT_BYTES   15792
#define HFRODOKEM_976_SHARED_SECRET_BYTES 24
#define HFRODOKEM_976_KEYPAIR_COINS_BYTES 88
#define HFRODOKEM_976_ENCAPS_COINS_BYTES  72

#define HFRODOKEM_1344_PUBLIC_KEY_BYTES   21520
#define HFRODOKEM_1344_SECRET_KEY_BYTES   43088
#define HFRODOKEM_1344_CIPHERTEXT_BYTES   21696
#define HFRODOKEM_1344_SHARED_SECRET_BYTES 32
#define HFRODOKEM_1344_KEYPAIR_COINS_BYTES 112
#define HFRODOKEM_1344_ENCAPS_COINS_BYTES  96

/** \brief FrodoKEM参数集 */
typedef enum hfrodokem_algorithm
{
    HFRODOKEM_640_AES = 0,
    HFRODOKEM_640_SHAKE,
    HFRODOKEM_976_AES,
    HFRODOKEM_976_SHAKE,
    HFRODOKEM_1344_AES,
    HFRODOKEM_1344_SHAKE
} hfrodokem_algorithm_t;

/** \brief 获取公钥长度
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \return size_t 公钥长度,算法无效时返回0
 */
size_t hfrodokem_public_key_size(hfrodokem_algorithm_t algorithm);

/** \brief 获取私钥长度
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \return size_t 私钥长度,算法无效时返回0
 */
size_t hfrodokem_secret_key_size(hfrodokem_algorithm_t algorithm);

/** \brief 获取密文长度
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \return size_t 密文长度,算法无效时返回0
 */
size_t hfrodokem_ciphertext_size(hfrodokem_algorithm_t algorithm);

/** \brief 获取共享密钥长度
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \return size_t 共享密钥长度,算法无效时返回0
 */
size_t hfrodokem_shared_secret_size(hfrodokem_algorithm_t algorithm);

/** \brief 获取密钥生成随机种子长度
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \return size_t 随机种子长度(s||seedSE||z),算法无效时返回0
 */
size_t hfrodokem_keypair_coins_size(hfrodokem_algorithm_t algorithm);

/** \brief 获取封装随机种子长度
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \return size_t 随机种子长度(mu||salt),算法无效时返回0
 */
size_t hfrodokem_encaps_coins_size(hfrodokem_algorithm_t algorithm);

/** \brief 生成FrodoKEM密钥对
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \param public_key uint8_t* 公钥(hfrodokem_public_key_size)
 * \param secret_key uint8_t* 私钥(hfrodokem_secret_key_size)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hfrodokem_keypair(hfrodokem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key);

/** \brief 确定性生成FrodoKEM密钥对
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param coins const uint8_t* 随机种子s||seedSE||z(hfrodokem_keypair_coins_size)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hfrodokem_keypair_derand(hfrodokem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins);

/** \brief FrodoKEM封装
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \param ciphertext uint8_t* 密文(hfrodokem_ciphertext_size)
 * \param shared_secret uint8_t* 共享密钥(hfrodokem_shared_secret_size)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hfrodokem_encaps(hfrodokem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key);

/** \brief 确定性FrodoKEM封装
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \param ciphertext uint8_t* 密文
 * \param shared_secret uint8_t* 共享密钥
 * \param public_key const uint8_t* 公钥
 * \param coins const uint8_t* 随机种子mu||salt(hfrodokem_encaps_coins_size)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hfrodokem_encaps_derand(hfrodokem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins);

/** \brief FrodoKEM解封装
 *
 * 密文被篡改时按FrodoKEM标准隐式拒绝,返回成功但共享密钥不同。
 *
 * \param algorithm hfrodokem_algorithm_t 算法
 * \param shared_secret uint8_t* 共享密钥
 * \param ciphertext const uint8_t* 密文
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hfrodokem_decaps(hfrodokem_algorithm_t algorithm,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key);

#ifdef __cplusplus
}
#endif

#endif // __HFRODOKEM_H__
