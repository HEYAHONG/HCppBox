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

#ifndef HPKCS12_KDF_MAX_OUTPUT_LENGTH
#define HPKCS12_KDF_MAX_OUTPUT_LENGTH 1024u
#endif

#ifndef HPKCS12_KDF_MAX_SALT_LENGTH
#define HPKCS12_KDF_MAX_SALT_LENGTH 256u
#endif

#ifndef HPKCS12_KDF_MAX_PASSWORD_LENGTH
#define HPKCS12_KDF_MAX_PASSWORD_LENGTH 256u
#endif

/*
 * PKCS#12 KDF摘要。
 */
typedef enum hpkcs12_kdf_hash
{
    HPKCS12_KDF_HASH_SHA1   =   1,  /**< SHA-1 */
    HPKCS12_KDF_HASH_SHA256 =   2,  /**< SHA-256 */
    HPKCS12_KDF_HASH_SHA224 =   3,  /**< SHA-224 */
    HPKCS12_KDF_HASH_SHA384 =   4,  /**< SHA-384 */
    HPKCS12_KDF_HASH_SHA512 =   5   /**< SHA-512 */
} hpkcs12_kdf_hash_t;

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
    HPKCS12_PARSE_STATUS_TOO_MANY_CERTS         = 3,    /**< 证书数量超过HPKCS12_MAX_CERTIFICATES */
    HPKCS12_PARSE_STATUS_UNSUPPORTED_VERSION    = 4     /**< PFX顶层版本不是RFC 7292规定的3 */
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
 * 顶层PFX版本必须为RFC 7292规定的3。
 * 存在MAC时校验MAC,包括id-PBMAC1(PBKDF2+HMAC-SHA1/SHA2/SHA3)。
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
 * 额外通过status区分普通解析失败、PBMAC1算法不受支持、证书数量超限与PFX版本不受支持。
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

/** \brief PKCS#12密钥派生函数(RFC 7292 Appendix B.2)
 *
 * 以id重复v次作为D,将salt与password分别补零至v的整数倍后拼接为I,
 * 迭代计算A=Hash^iterations(D||I)并更新I,输出A的前output_length字节。
 *
 * \param password const uint8_t* 口令,password_length为0时可为NULL
 * \param password_length size_t 口令长度,最大为HPKCS12_KDF_MAX_PASSWORD_LENGTH
 * \param salt const uint8_t* 盐,salt_length为0时可为NULL
 * \param salt_length size_t 盐长度,最大为HPKCS12_KDF_MAX_SALT_LENGTH
 * \param id uint8_t 用途,1=密钥,2=IV,3=MAC
 * \param iterations uint32_t 迭代次数,范围1~HPKCS12_MAX_KDF_ITERATIONS
 * \param hash hpkcs12_kdf_hash_t 摘要
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,范围1~HPKCS12_KDF_MAX_OUTPUT_LENGTH
 * \return int 0=成功,-1=参数错误
 */
int hpkcs12_kdf(const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint8_t id,uint32_t iterations,hpkcs12_kdf_hash_t hash,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPKCS12_H__
