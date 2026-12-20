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
#include "../hdefaults.h"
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

#ifndef HPKCS12_MAX_SECRET_BAGS
#define HPKCS12_MAX_SECRET_BAGS 16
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

/** \brief PKCS#12 secretBag
 *
 * secretType必须为pkcs8ShroudedKeyBag(1.2.840.113549.1.12.10.1.2)，
 * secretValue为[0] EXPLICIT OCTET STRING，其内容为DER EncryptedPrivateKeyInfo(X509_SIG)。
 * 解析时使用PFX口令解密为PKCS#8 PrivateKeyInfo并提取对称密钥算法OID与原始密钥字节。
 */
typedef struct
{
    uint8_t *type_oid;                  /**< secretType OID内容字节(DER OBJECT IDENTIFIER值,不含TLV头) */
    size_t type_oid_length;
    uint8_t *secret_value;              /**< secretValue中的OCTET STRING内容(EncryptedPrivateKeyInfo DER) */
    size_t secret_value_length;
    uint8_t *key_der;                   /**< 解密后的PKCS#8 PrivateKeyInfo DER */
    size_t key_length;
    uint8_t *key_algorithm_oid;         /**< 解密后PKCS#8中的对称密钥算法OID内容字节 */
    size_t key_algorithm_oid_length;
    uint8_t *key_value;                 /**< 解密后PKCS#8中的原始密钥字节 */
    size_t key_value_length;
}   hpkcs12_secret_bag_t;

typedef struct
{
    uint8_t *key_der;
    size_t key_length;
    uint8_t *certificate_ders[HPKCS12_MAX_CERTIFICATES];
    size_t certificate_lengths[HPKCS12_MAX_CERTIFICATES];
    size_t certificate_count;
    /* 以下字段为ABI扩展：末尾追加secretBag结果。 */
    size_t secret_bag_count;
    hpkcs12_secret_bag_t secret_bags[HPKCS12_MAX_SECRET_BAGS];
}   hpkcs12_result_t;

/** \brief PKCS#12解析状态
 */
typedef enum
{
    HPKCS12_PARSE_STATUS_OK                     = 0,    /**< 解析成功 */
    HPKCS12_PARSE_STATUS_ERROR                  = 1,    /**< 解析失败 */
    HPKCS12_PARSE_STATUS_UNSUPPORTED_PBMAC1     = 2,    /**< MAC使用id-PBMAC1,但KDF或MAC算法不受支持 */
    HPKCS12_PARSE_STATUS_TOO_MANY_CERTS         = 3,    /**< 证书数量超过HPKCS12_MAX_CERTIFICATES */
    HPKCS12_PARSE_STATUS_UNSUPPORTED_VERSION    = 4,    /**< PFX顶层版本不是RFC 7292规定的3 */
    HPKCS12_PARSE_STATUS_TOO_MANY_SECRET_BAGS   = 5,    /**< secretBag数量超过HPKCS12_MAX_SECRET_BAGS */
    HPKCS12_PARSE_STATUS_UNSUPPORTED_SECRET_BAG = 6     /**< 未知secretType或secretValue编码不受支持 */
}   hpkcs12_parse_status_t;

/** \brief 选择性解析项目位掩码
 *
 * 默认解析(parse/parse_ex)等价于全部项目。未选择的项目不会输出或解密，
 * 但仍验证SafeBag/secretBag结构与secretType合法性。
 */
#define HPKCS12_PARSE_ITEM_KEY          (1u<<0)     /**< keyBag/pkcs8ShroudedKeyBag (result->key_der) */
#define HPKCS12_PARSE_ITEM_CERTIFICATES (1u<<1)     /**< certBag (result->certificate_ders) */
#define HPKCS12_PARSE_ITEM_SECRET_BAGS  (1u<<2)     /**< secretBag (result->secret_bags) */
#define HPKCS12_PARSE_ITEM_ALL          (HPKCS12_PARSE_ITEM_KEY|HPKCS12_PARSE_ITEM_CERTIFICATES|HPKCS12_PARSE_ITEM_SECRET_BAGS)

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
 * 支持data/encryptedData认证安全容器、keyBag、pkcs8ShroudedKeyBag、certBag与secretBag
 * (secretType为pkcs8ShroudedKeyBag的Java keytool对称密钥表示),以及嵌套safeContentsBag。
 * 顶层PFX版本必须为RFC 7292规定的3。
 * 存在MAC时校验MAC,包括id-PBMAC1(PBKDF2+HMAC-SHA1/SHA2/SHA3)。
 * 证书数量超过HPKCS12_MAX_CERTIFICATES或secretBag数量超过HPKCS12_MAX_SECRET_BAGS时
 * 返回false并清理result。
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
 * 额外通过status区分普通解析失败、PBMAC1算法不受支持、证书数量超限、secretBag数量超限、
 * 未知secretType与PFX版本不受支持。
 * 证书数量超限时返回false,status为HPKCS12_PARSE_STATUS_TOO_MANY_CERTS,
 * result保留已解析的密钥与证书,调用者仍需hpkcs12_result_free释放。
 * secretBag数量超限或secretType/编码不受支持时失败关闭并清理result。
 *
 * \param status hpkcs12_parse_status_t* 状态输出(可为NULL)
 * \return bool 是否成功
 *
 * 注意:PKCS#12 MAC与PBES1口令使用BMPString,无法表示非BMP字符(如UTF-8四字节字符),
 * 包含此类字符的密码会被拒绝。
 */
bool hpkcs12_parse_ex(const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,hpkcs12_result_t *result,hpkcs12_parse_status_t *status);

/** \brief 选择性解析PKCS#12 PFX
 *
 * items为HPKCS12_PARSE_ITEM_*位掩码；未选择项目不输出/不解密，但仍进行结构校验。
 * 状态语义与hpkcs12_parse_ex一致；items含未知位时返回false且status为HPKCS12_PARSE_STATUS_ERROR。
 *
 * \param items uint32_t 解析项目位掩码
 * \param status hpkcs12_parse_status_t* 状态输出(可为NULL)
 * \return bool 是否成功
 */
bool hpkcs12_parse_selective(const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,uint32_t items,hpkcs12_result_t *result,hpkcs12_parse_status_t *status);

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
