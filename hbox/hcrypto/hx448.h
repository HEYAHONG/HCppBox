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

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX448_H__
