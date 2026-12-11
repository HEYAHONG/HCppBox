/***************************************************************
 * Name:      hpkcs12.h
 * Purpose:   声明hpkcs12接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPKCS12_H__
#define __HPKCS12_H__
#include "stdint.h"
#include "stdlib.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HPKCS12_MAX_CERTIFICATES
#define HPKCS12_MAX_CERTIFICATES 16
#endif

#ifndef HPKCS12_MAX_KDF_ITERATIONS
#define HPKCS12_MAX_KDF_ITERATIONS 10000000u
#endif

typedef struct
{
    uint8_t *key_der;
    size_t key_length;
    uint8_t *certificate_ders[HPKCS12_MAX_CERTIFICATES];
    size_t certificate_lengths[HPKCS12_MAX_CERTIFICATES];
    size_t certificate_count;
}   hpkcs12_result_t;

/** \brief PKCS#12解析状态
 */
typedef enum
{
    HPKCS12_PARSE_STATUS_OK                     = 0,    /**< 解析成功 */
    HPKCS12_PARSE_STATUS_ERROR                  = 1,    /**< 解析失败 */
    HPKCS12_PARSE_STATUS_UNSUPPORTED_PBMAC1     = 2,    /**< MAC使用id-PBMAC1,但KDF或MAC算法不受支持 */
    HPKCS12_PARSE_STATUS_TOO_MANY_CERTS         = 3     /**< 证书数量超过HPKCS12_MAX_CERTIFICATES */
}   hpkcs12_parse_status_t;

/** \brief 解密PKCS#8 EncryptedPrivateKeyInfo
 *
 * 支持PBES2 + PBKDF2 + AES-CBC。
 *
 * \param encrypted_der const uint8_t* 加密私钥DER
 * \param encrypted_length size_t 长度
 * \param password const uint8_t* 密码
 * \param password_length size_t 密码长度
 * \param plain_der uint8_t** 输出PKCS#8 PrivateKeyInfo DER（hmalloc分配）
 * \param plain_length size_t* 输出长度
 * \return bool 是否成功
 */
bool hpkcs8_decrypt(const uint8_t *encrypted_der,size_t encrypted_length,const uint8_t *password,size_t password_length,uint8_t **plain_der,size_t *plain_length);

/** \brief 解析PKCS#12 PFX
 *
 * 支持data/encryptedData认证安全容器、keyBag、pkcs8ShroudedKeyBag、certBag。
 * 存在MAC时校验MAC,包括id-PBMAC1(PBKDF2+HMAC-SHA1/SHA2)。
 * 证书数量超过HPKCS12_MAX_CERTIFICATES时返回false并释放result。
 *
 * \param pfx const uint8_t* PFX DER
 * \param pfx_length size_t 长度
 * \param password const uint8_t* 密码
 * \param password_length size_t 密码长度
 * \param result hpkcs12_result_t* 输出
 * \return bool 是否成功
 *
 * 注意:PKCS#12 MAC与PBES1口令使用BMPString,无法表示非BMP字符(如UTF-8四字节字符),
 * 包含此类字符的密码会被拒绝。
 */
bool hpkcs12_parse(const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,hpkcs12_result_t *result);

/** \brief 解析PKCS#12 PFX并返回状态
 *
 * 额外通过status区分普通解析失败、PBMAC1算法不受支持与证书数量超限。
 * 证书数量超限时返回false,status为HPKCS12_PARSE_STATUS_TOO_MANY_CERTS,
 * result保留已解析的密钥与前HPKCS12_MAX_CERTIFICATES张证书,调用者仍需hpkcs12_result_free释放。
 *
 * \param status hpkcs12_parse_status_t* 状态输出(可为NULL)
 * \return bool 是否成功
 *
 * 注意:PKCS#12 MAC与PBES1口令使用BMPString,无法表示非BMP字符(如UTF-8四字节字符),
 * 包含此类字符的密码会被拒绝。
 */
bool hpkcs12_parse_ex(const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,hpkcs12_result_t *result,hpkcs12_parse_status_t *status);

/** \brief 释放解析结果
 */
void hpkcs12_result_free(hpkcs12_result_t *result);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPKCS12_H__
