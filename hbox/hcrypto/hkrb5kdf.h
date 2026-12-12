/***************************************************************
 * Name:      hkrb5kdf.h
 * Purpose:   声明Kerberos 5 KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HKRB5KDF_H__
#define __HKRB5KDF_H__

#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief Kerberos 5 KDF使用的加密算法(RFC 3961)
 */
typedef enum hkrb5kdf_cipher
{
    HKRB5KDF_CIPHER_DES3_CBC    =   1,  /**< DES-EDE3-CBC */
    HKRB5KDF_CIPHER_AES128_CBC  =   2,  /**< AES-128-CBC */
    HKRB5KDF_CIPHER_AES192_CBC  =   3,  /**< AES-192-CBC */
    HKRB5KDF_CIPHER_AES256_CBC  =   4   /**< AES-256-CBC */
} hkrb5kdf_cipher_t;

/** \brief Kerberos 5 KDF(RFC 3961 第5.1节)
 *
 * 将constant通过n-fold扩展到加密算法块长,再以key进行无填充加密,
 * 连续加密产生的密文作为下一个输入块。DES3输出24字节时按RFC 3961
 * 第6.3.1节修正密钥奇偶校验位。
 *
 * \param cipher hkrb5kdf_cipher_t 加密算法
 * \param key const uint8_t* 密钥
 * \param key_length size_t 密钥长度,DES3必须为24,AES必须为16/24/32
 * \param constant const uint8_t* 常量
 * \param constant_length size_t 常量长度,范围为1~块大小
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,通常等于密钥长度,DES3允许21
 * \return int 0=成功,-1=参数错误
 */
int hkrb5kdf(hkrb5kdf_cipher_t cipher,const uint8_t *key,size_t key_length,const uint8_t *constant,size_t constant_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HKRB5KDF_H__
