/***************************************************************
 * Name:      hecdh.h
 * Purpose:   声明ECDH KEM接口(NIST素域曲线)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HECDH_H__
#define __HECDH_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HECDH_KEM_MAX_PRIVATE_KEY_SIZE      (66)
#define HECDH_KEM_MAX_PUBLIC_KEY_SIZE       (133)
#define HECDH_KEM_MAX_SHARED_SECRET_SIZE    (66)

typedef enum
{
    HECDH_KEM_SECP256R1     = 1,    /**< NIST P-256 */
    HECDH_KEM_SECP384R1     = 2,    /**< NIST P-384 */
    HECDH_KEM_SECP521R1     = 3     /**< NIST P-521 */
}   hecdh_kem_curve_t;

/** \brief 获取KEM私钥长度
 *
 * \param curve hecdh_kem_curve_t 曲线
 * \return size_t 私钥长度,0表示曲线无效
 *
 */
size_t hecdh_kem_private_key_size(hecdh_kem_curve_t curve);

/** \brief 获取KEM公钥/密文长度
 *
 * 公钥与密文均为SEC1未压缩编码,即0x04||X||Y。
 *
 * \param curve hecdh_kem_curve_t 曲线
 * \return size_t 公钥长度,0表示曲线无效
 *
 */
size_t hecdh_kem_public_key_size(hecdh_kem_curve_t curve);

/** \brief 获取KEM共享密钥长度
 *
 * 共享密钥为ECDH结果的X坐标(大端模式)。
 *
 * \param curve hecdh_kem_curve_t 曲线
 * \return size_t 共享密钥长度,0表示曲线无效
 *
 */
size_t hecdh_kem_shared_secret_size(hecdh_kem_curve_t curve);

/** \brief 生成KEM密钥对
 *
 * \param curve hecdh_kem_curve_t 曲线
 * \param public_key uint8_t* 公钥输出(SEC1未压缩)
 * \param public_key_length size_t* 输入为公钥缓冲区容量,输出为公钥长度
 * \param private_key uint8_t* 私钥输出
 * \param private_key_length size_t* 输入为私钥缓冲区容量,输出为私钥长度
 * \return bool 是否成功
 *
 */
bool hecdh_kem_keygen(hecdh_kem_curve_t curve,uint8_t *public_key,size_t *public_key_length,uint8_t *private_key,size_t *private_key_length);

/** \brief KEM封装
 *
 * 生成临时密钥对,密文为临时公钥(SEC1未压缩),共享密钥为临时私钥与接收方公钥的ECDH结果。
 *
 * \param curve hecdh_kem_curve_t 曲线
 * \param recipient_public_key const uint8_t* 接收方公钥(SEC1未压缩)
 * \param recipient_public_key_length size_t 接收方公钥长度
 * \param ciphertext uint8_t* 密文输出(SEC1未压缩临时公钥)
 * \param ciphertext_length size_t* 输入为密文缓冲区容量,输出为密文长度
 * \param shared_secret uint8_t* 共享密钥输出
 * \param shared_secret_length size_t* 输入为共享密钥缓冲区容量,输出为共享密钥长度
 * \return bool 是否成功
 *
 */
bool hecdh_kem_encapsulate(hecdh_kem_curve_t curve,const uint8_t *recipient_public_key,size_t recipient_public_key_length,uint8_t *ciphertext,size_t *ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length);

/** \brief KEM解封装
 *
 * 校验密文为合法SEC1未压缩点,共享密钥为私钥与密文的ECDH结果。
 *
 * \param curve hecdh_kem_curve_t 曲线
 * \param private_key const uint8_t* 接收方私钥
 * \param private_key_length size_t 私钥长度
 * \param ciphertext const uint8_t* 密文(SEC1未压缩临时公钥)
 * \param ciphertext_length size_t 密文长度
 * \param shared_secret uint8_t* 共享密钥输出
 * \param shared_secret_length size_t* 输入为共享密钥缓冲区容量,输出为共享密钥长度
 * \return bool 是否成功
 *
 */
bool hecdh_kem_decapsulate(hecdh_kem_curve_t curve,const uint8_t *private_key,size_t private_key_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HECDH_H__
