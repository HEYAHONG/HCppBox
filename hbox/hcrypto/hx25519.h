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

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX25519_H__
