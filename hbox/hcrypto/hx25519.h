/***************************************************************
 * Name:      hx25519.h
 * Purpose:   声明hx25519接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX25519_H__
#define __HX25519_H__
#include "stdint.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HX25519_BYTES   (32)

/** \brief X25519标量乘法
 *
 * \param output uint8_t[32] 输出u坐标
 * \param scalar const uint8_t[32] 标量
 * \param point const uint8_t[32] 输入u坐标
 */
void hx25519_scalarmult(uint8_t output[HX25519_BYTES],const uint8_t scalar[HX25519_BYTES],const uint8_t point[HX25519_BYTES]);

/** \brief X25519密钥生成
 *
 * \param public_key uint8_t[32] 公钥
 * \param private_key uint8_t[32] 私钥
 * \return bool 是否成功
 */
bool hx25519_keygen(uint8_t public_key[HX25519_BYTES],uint8_t private_key[HX25519_BYTES]);

/** \brief X25519 KEM密钥生成
 *
 * 与hx25519_keygen相同,公钥为u坐标,私钥为原始标量。
 *
 * \param public_key uint8_t[32] 公钥
 * \param private_key uint8_t[32] 私钥
 * \return bool 是否成功
 */
bool hx25519_kem_keygen(uint8_t public_key[HX25519_BYTES],uint8_t private_key[HX25519_BYTES]);

/** \brief X25519 KEM封装
 *
 * 生成临时密钥对,密文为临时公钥,共享密钥为临时私钥与接收方公钥的X25519结果。
 *
 * \param recipient_public_key const uint8_t[32] 接收方公钥
 * \param ciphertext uint8_t[32] 密文(临时公钥)
 * \param shared_secret uint8_t[32] 共享密钥
 * \return bool 是否成功
 */
bool hx25519_kem_encapsulate(const uint8_t recipient_public_key[HX25519_BYTES],uint8_t ciphertext[HX25519_BYTES],uint8_t shared_secret[HX25519_BYTES]);

/** \brief X25519 KEM解封装
 *
 * 共享密钥为私钥与密文的X25519结果。结果全零时视为失败。
 *
 * \param private_key const uint8_t[32] 接收方私钥
 * \param ciphertext const uint8_t[32] 密文(临时公钥)
 * \param shared_secret uint8_t[32] 共享密钥
 * \return bool 是否成功
 */
bool hx25519_kem_decapsulate(const uint8_t private_key[HX25519_BYTES],const uint8_t ciphertext[HX25519_BYTES],uint8_t shared_secret[HX25519_BYTES]);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX25519_H__
