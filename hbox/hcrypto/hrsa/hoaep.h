/***************************************************************
 * Name:      hoaep.h
 * Purpose:   声明RSAES-OAEP接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HOAEP_H__
#define __HOAEP_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hrsa_key.h"
#include "hrsa1024.h"
#include "hrsa2048.h"
#include "hrsa3072.h"
#include "hrsa4096.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HRSA_OAEP_MAX_KEY_BYTES     (HRSA_KEY_MAX_BYTES)
#define HRSA_OAEP_MAX_HASH_BYTES    (64)

typedef union
{
    hrsa1024_context_t  rsa1024;
    hrsa2048_context_t  rsa2048;
    hrsa3072_context_t  rsa3072;
    hrsa4096_context_t  rsa4096;
}   hrsa_oaep_rsa_context_t;

typedef struct
{
    hrsa_oaep_rsa_context_t rsa;
    uint8_t                 db[HRSA_OAEP_MAX_KEY_BYTES];
    uint8_t                 seed[HRSA_OAEP_MAX_HASH_BYTES];
    uint8_t                 lhash[HRSA_OAEP_MAX_HASH_BYTES];
}   hrsa_oaep_context_t;

typedef enum
{
    HRSA_OAEP_HASH_SHA1     = 1,
    HRSA_OAEP_HASH_SHA224   = 2,
    HRSA_OAEP_HASH_SHA256   = 3,
    HRSA_OAEP_HASH_SHA384   = 4,
    HRSA_OAEP_HASH_SHA512   = 5
}   hrsa_oaep_hash_t;

/** \brief 获取摘要长度
 *
 * \param hash hrsa_oaep_hash_t 摘要算法
 * \return size_t 摘要长度(0表示不支持)
 *
 */
size_t hrsa_oaep_hash_length(hrsa_oaep_hash_t hash);

/** \brief RSAES-OAEP加密(PKCS#1 v2.2)
 *
 * MGF1使用与摘要相同的哈希算法,标签可选(NULL且长度为0表示无标签)。
 *
 * \param ctx hrsa_oaep_context_t* 上下文
 * \param hash hrsa_oaep_hash_t 摘要算法
 * \param label const uint8_t* 标签
 * \param label_length size_t 标签长度
 * \param message const uint8_t* 明文
 * \param message_length size_t 明文长度
 * \param key const hrsa_key_t* 公钥(需要n与e)
 * \param ciphertext uint8_t* 密文输出,长度为密钥模数字节数
 * \param ciphertext_length size_t* 输入为密文缓冲区容量,输出为密文长度
 * \return bool 是否成功
 *
 */
bool hrsa_oaep_encrypt(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,uint8_t *ciphertext,size_t *ciphertext_length);

/** \brief RSAES-OAEP加密(指定随机种子)
 *
 * 种子长度必须等于摘要长度。
 *
 * \param seed const uint8_t* 随机种子
 * \param seed_length size_t 随机种子长度
 * \return bool 是否成功
 *
 */
bool hrsa_oaep_encrypt_with_seed(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,const uint8_t *seed,size_t seed_length,uint8_t *ciphertext,size_t *ciphertext_length);

/** \brief RSAES-OAEP加密(独立MGF1摘要)
 *
 * hash用于标签摘要与种子长度,mgf_hash用于MGF1。
 */
bool hrsa_oaep_encrypt_ex(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,hrsa_oaep_hash_t mgf_hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,uint8_t *ciphertext,size_t *ciphertext_length);

/** \brief RSAES-OAEP加密(指定随机种子与独立MGF1摘要) */
bool hrsa_oaep_encrypt_with_seed_ex(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,hrsa_oaep_hash_t mgf_hash,const uint8_t *label,size_t label_length,const uint8_t *message,size_t message_length,const hrsa_key_t *key,const uint8_t *seed,size_t seed_length,uint8_t *ciphertext,size_t *ciphertext_length);

/** \brief RSAES-OAEP解密(PKCS#1 v2.2)
 *
 * 解密失败时不区分具体原因,统一返回false。
 *
 * \param ctx hrsa_oaep_context_t* 上下文
 * \param hash hrsa_oaep_hash_t 摘要算法
 * \param label const uint8_t* 标签
 * \param label_length size_t 标签长度
 * \param ciphertext const uint8_t* 密文
 * \param ciphertext_length size_t 密文长度,必须等于密钥模数字节数
 * \param key const hrsa_key_t* 私钥(需要n与d)
 * \param message uint8_t* 明文输出
 * \param message_length size_t* 输入为明文缓冲区容量,输出为明文长度
 * \return bool 是否成功
 *
 */
bool hrsa_oaep_decrypt(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,const uint8_t *label,size_t label_length,const uint8_t *ciphertext,size_t ciphertext_length,const hrsa_key_t *key,uint8_t *message,size_t *message_length);

/** \brief RSAES-OAEP解密(独立MGF1摘要) */
bool hrsa_oaep_decrypt_ex(hrsa_oaep_context_t *ctx,hrsa_oaep_hash_t hash,hrsa_oaep_hash_t mgf_hash,const uint8_t *label,size_t label_length,const uint8_t *ciphertext,size_t ciphertext_length,const hrsa_key_t *key,uint8_t *message,size_t *message_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HOAEP_H__
