/***************************************************************
 * Name:      hx448.h
 * Purpose:   声明hx448接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX448_H__
#define __HX448_H__
#include "stdint.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HX448_BYTES 56

/** \brief X448标量乘
 *
 * 输入/输出均为小端字节序。
 */
void hx448_scalarmult(uint8_t output[HX448_BYTES],const uint8_t scalar[HX448_BYTES],const uint8_t point[HX448_BYTES]);

/** \brief 生成X448密钥对
 */
bool hx448_keygen(uint8_t public_key[HX448_BYTES],uint8_t private_key[HX448_BYTES]);

/** \brief X448 KEM密钥生成
 *
 * 与hx448_keygen相同,公钥为u坐标,私钥为原始标量。
 *
 * \param public_key uint8_t[56] 公钥
 * \param private_key uint8_t[56] 私钥
 * \return bool 是否成功
 */
bool hx448_kem_keygen(uint8_t public_key[HX448_BYTES],uint8_t private_key[HX448_BYTES]);

/** \brief X448 KEM封装
 *
 * 生成临时密钥对,密文为临时公钥,共享密钥为临时私钥与接收方公钥的X448结果。
 *
 * \param recipient_public_key const uint8_t[56] 接收方公钥
 * \param ciphertext uint8_t[56] 密文(临时公钥)
 * \param shared_secret uint8_t[56] 共享密钥
 * \return bool 是否成功
 */
bool hx448_kem_encapsulate(const uint8_t recipient_public_key[HX448_BYTES],uint8_t ciphertext[HX448_BYTES],uint8_t shared_secret[HX448_BYTES]);

/** \brief X448 KEM解封装
 *
 * 共享密钥为私钥与密文的X448结果。结果全零时视为失败。
 *
 * \param private_key const uint8_t[56] 接收方私钥
 * \param ciphertext const uint8_t[56] 密文(临时公钥)
 * \param shared_secret uint8_t[56] 共享密钥
 * \return bool 是否成功
 */
bool hx448_kem_decapsulate(const uint8_t private_key[HX448_BYTES],const uint8_t ciphertext[HX448_BYTES],uint8_t shared_secret[HX448_BYTES]);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX448_H__
