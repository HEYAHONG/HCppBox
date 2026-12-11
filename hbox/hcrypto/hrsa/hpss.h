/***************************************************************
 * Name:      hpss.h
 * Purpose:   声明hpss接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPSS_H__
#define __HPSS_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "hrsa1024.h"
#include "hrsa2048.h"
#include "hrsa3072.h"
#include "hrsa4096.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HPSS_MAX_KEY_BYTES      (512)
#define HPSS_MAX_HASH_BYTES     (64)
#define HPSS_MAX_SALT_BYTES     (HPSS_MAX_KEY_BYTES)

typedef union
{
    hrsa1024_context_t  rsa1024;
    hrsa2048_context_t  rsa2048;
    hrsa3072_context_t  rsa3072;
    hrsa4096_context_t  rsa4096;
}   hpss_rsa_context_t;

typedef struct
{
    hpss_rsa_context_t  rsa;
    uint8_t             em[HPSS_MAX_KEY_BYTES];
    uint8_t             db[HPSS_MAX_KEY_BYTES];
    uint8_t             h[HPSS_MAX_HASH_BYTES];
    uint8_t             mhash[HPSS_MAX_HASH_BYTES];
}   hpss_context_t;

typedef enum
{
    HPSS_HASH_SHA1      = 1,
    HPSS_HASH_SHA224    = 2,
    HPSS_HASH_SHA256    = 3,
    HPSS_HASH_SHA384    = 4,
    HPSS_HASH_SHA512    = 5
}   hpss_hash_algorithm_t;

/** \brief 获取摘要长度
 *
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \return size_t 摘要长度(0表示不支持)
 *
 */
size_t hpss_hash_length(hpss_hash_algorithm_t hash);

typedef struct
{
    uint8_t n[HPSS_MAX_KEY_BYTES];      /**< 模数,大端模式 */
    size_t  n_length;
    uint8_t e[HPSS_MAX_KEY_BYTES];      /**< 公钥指数,大端模式 */
    size_t  e_length;
    uint8_t d[HPSS_MAX_KEY_BYTES];      /**< 私钥指数,大端模式 */
    size_t  d_length;
    uint8_t p[HPSS_MAX_KEY_BYTES];      /**< CRT p,大端模式 */
    size_t  p_length;
    uint8_t q[HPSS_MAX_KEY_BYTES];      /**< CRT q,大端模式 */
    size_t  q_length;
    uint8_t dp[HPSS_MAX_KEY_BYTES];     /**< CRT dp,大端模式 */
    size_t  dp_length;
    uint8_t dq[HPSS_MAX_KEY_BYTES];     /**< CRT dq,大端模式 */
    size_t  dq_length;
    uint8_t qinv[HPSS_MAX_KEY_BYTES];   /**< CRT qinv,大端模式 */
    size_t  qinv_length;
}   hpss_key_t;

/** \brief 获取密钥模数位数
 *
 * \param key const hpss_key_t* 密钥
 * \return size_t 密钥模数位数(0表示不支持)
 *
 */
size_t hpss_key_bits(const hpss_key_t *key);

/** \brief EMSA-PSS编码
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param mhash const uint8_t* 消息摘要
 * \param mhash_length size_t 消息摘要长度
 * \param em_bits size_t 编码位数
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param em uint8_t* 编码输出
 * \param em_length size_t 编码输出长度
 * \return bool 是否成功
 *
 */
bool hpss_emsa_pss_encode(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length);

/** \brief EMSA-PSS编码(可指定MGF1摘要)
 */
bool hpss_emsa_pss_encode_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length);

/** \brief EMSA-PSS验证
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param mhash const uint8_t* 消息摘要
 * \param mhash_length size_t 消息摘要长度
 * \param em_bits size_t 编码位数
 * \param em const uint8_t* 编码
 * \param em_length size_t 编码长度
 * \return bool 是否验证通过
 *
 */
bool hpss_emsa_pss_verify(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length);

/** \brief EMSA-PSS验证(可指定MGF1摘要)
 */
bool hpss_emsa_pss_verify_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length);

/** \brief RSA-PSS签名(随机盐)
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param key const hpss_key_t* 私钥(需要n与d)
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 *
 */
bool hpss_sign(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,uint8_t *signature,size_t *signature_length);

/** \brief RSA-PSS签名(指定盐)
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param key const hpss_key_t* 私钥(需要n与d)
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 *
 */
bool hpss_sign_with_salt(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length);

/** \brief RSA-PSS签名(指定盐与MGF1摘要)
 */
bool hpss_sign_with_salt_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length);

/** \brief RSA-PSS验签
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param key const hpss_key_t* 公钥(需要n与e)
 * \param signature const uint8_t* 签名
 * \param signature_length size_t 签名长度
 * \return bool 是否验证通过
 *
 */
bool hpss_verify(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length);

/** \brief RSA-PSS验签(可指定MGF1摘要)
 */
bool hpss_verify_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length);

/** \brief RSA-PSS验签(校验盐长度并指定MGF1摘要)
 *
 * \param salt_length size_t 签名参数中要求的盐长度
 */
bool hpss_verify_with_salt_length_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length,size_t salt_length);


/** \brief 获取hpss上下文所需缓冲区大小 */
size_t hpss_context_size(void);

/** \brief 获取hpss上下文所需缓冲区对齐 */
size_t hpss_context_alignment(void);

/** \brief 在用户缓冲区中初始化hpss上下文
 *
 * \param buffer void* 用户缓冲区，需满足hpss_context_alignment()对齐
 * \param buffer_size size_t 缓冲区大小
 * \return hpss_context_t* 成功返回上下文，失败返回NULL
 */
hpss_context_t *hpss_context_init(void *buffer,size_t buffer_size);

/** \brief 反初始化hpss上下文 */
void hpss_context_deinit(hpss_context_t *ctx);

/** \brief 创建hpss上下文 */
hpss_context_t *hpss_context_create(void);

/** \brief 释放hpss上下文 */
void hpss_context_destroy(hpss_context_t *ctx);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPSS_H__
