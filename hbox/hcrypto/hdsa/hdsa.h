/***************************************************************
 * Name:      hdsa.h
 * Purpose:   声明hdsa接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HDSA_API_H__
#define __HDSA_API_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "../hbignum.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HDSA_MAX_P_BYTES            (384)       /**< 支持最大3072位p */
#define HDSA_MAX_Q_BYTES            (32)        /**< 支持最大256位q */
#define HDSA_SIGNATURE_SIZE         (HDSA_MAX_Q_BYTES*2)
#define HDSA_MAX_DIGEST_BYTES       (64)        /**< 支持最大摘要长度(SHA-512) */

typedef struct
{
    uint8_t p[HDSA_MAX_P_BYTES];
    size_t  p_length;
    uint8_t q[HDSA_MAX_Q_BYTES];
    size_t  q_length;
    uint8_t g[HDSA_MAX_P_BYTES];
    size_t  g_length;
    uint8_t y[HDSA_MAX_P_BYTES];
    size_t  y_length;
    uint8_t x[HDSA_MAX_Q_BYTES];
    size_t  x_length;
}   hdsa_key_t;

/** \brief 生成DSA参数(p,q,g)
 *
 * 支持(p,q)组合:1024/160、2048/224、2048/256与3072/256。
 * 仅修改p/q/g及其长度,y/x等其它字段保持不变。
 *
 * \param key hdsa_key_t* 密钥(输出p,q,g)
 * \param p_bits uint16_t 素数p位数
 * \param q_bits uint16_t 素数q位数
 * \return bool 是否成功
 *
 */
bool hdsa_params_generate(hdsa_key_t *key,uint16_t p_bits,uint16_t q_bits);

/** \brief 检查DSA参数是否有效
 *
 * 检查q最小160位、(p,q)为FIPS 186允许的L/N组合(1024/160、2048/224、
 * 2048/256、3072/256)、p/q素数性、1<g<p、q<p、q|p-1与g^q mod p=1。
 *
 * \param key const hdsa_key_t* 密钥(需要p,q,g)
 * \return bool 是否有效
 *
 */
bool hdsa_params_is_ok(const hdsa_key_t *key);

typedef struct
{
    huint6144_t state[4];
    huint6144_t p;
    huint6144_t q;
    huint6144_t g;
    huint6144_t exp;
    huint6144_t t1;
    huint6144_t t2;
    huint6144_t t3;
    huint6144_t t4;
}   hdsa_context_t;

typedef enum
{
    HDSA_HASH_SHA1      = 1,
    HDSA_HASH_SHA224    = 2,
    HDSA_HASH_SHA256    = 3,
    HDSA_HASH_SHA384    = 4,
    HDSA_HASH_SHA512    = 5
}   hdsa_hash_algorithm_t;

/** \brief 获取摘要长度
 *
 * \param hash hdsa_hash_algorithm_t 摘要算法
 * \return size_t 摘要长度(0表示不支持)
 *
 */
size_t hdsa_hash_length(hdsa_hash_algorithm_t hash);

/** \brief DSA签名(摘要)
 *
 * \param ctx hdsa_context_t* 上下文
 * \param key const hdsa_key_t* 密钥(需要p,q,g,x)
 * \param digest const uint8_t* 摘要
 * \param digest_length size_t 摘要长度
 * \param signature uint8_t* 签名输出(r||s,每部分q_length字节)
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 *
 */
bool hdsa_sign(hdsa_context_t *ctx,const hdsa_key_t *key,const uint8_t *digest,size_t digest_length,uint8_t *signature,size_t *signature_length);

/** \brief DSA签名(摘要,带输出容量检查)
 *
 * signature_length在调用时为签名缓冲区容量,成功时为实际签名长度。
 *
 * \param ctx hdsa_context_t* 上下文
 * \param key const hdsa_key_t* 密钥(需要p,q,g,x)
 * \param digest const uint8_t* 摘要
 * \param digest_length size_t 摘要长度
 * \param signature uint8_t* 签名输出(r||s,每部分q_length字节)
 * \param signature_length size_t* 输入为缓冲区容量,输出为签名长度
 * \return bool 是否成功
 *
 */
bool hdsa_sign_ex(hdsa_context_t *ctx,const hdsa_key_t *key,const uint8_t *digest,size_t digest_length,uint8_t *signature,size_t *signature_length);

/** \brief DSA验签(摘要)
 *
 * \param ctx hdsa_context_t* 上下文
 * \param key const hdsa_key_t* 密钥(需要p,q,g,y)
 * \param digest const uint8_t* 摘要
 * \param digest_length size_t 摘要长度
 * \param signature const uint8_t* 签名(r||s,每部分q_length字节)
 * \param signature_length size_t 签名长度
 * \return bool 是否验证通过
 *
 */
bool hdsa_verify(hdsa_context_t *ctx,const hdsa_key_t *key,const uint8_t *digest,size_t digest_length,const uint8_t *signature,size_t signature_length);

/** \brief DSA签名(消息)
 *
 * \param ctx hdsa_context_t* 上下文
 * \param hash hdsa_hash_algorithm_t 摘要算法
 * \param key const hdsa_key_t* 密钥(需要p,q,g,x)
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param signature uint8_t* 签名输出(r||s,每部分q_length字节)
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 *
 */
bool hdsa_sign_message(hdsa_context_t *ctx,hdsa_hash_algorithm_t hash,const hdsa_key_t *key,const uint8_t *message,size_t message_length,uint8_t *signature,size_t *signature_length);

/** \brief DSA签名(消息,带输出容量检查)
 *
 * signature_length在调用时为签名缓冲区容量,成功时为实际签名长度。
 *
 * \param ctx hdsa_context_t* 上下文
 * \param hash hdsa_hash_algorithm_t 摘要算法
 * \param key const hdsa_key_t* 密钥(需要p,q,g,x)
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param signature uint8_t* 签名输出(r||s,每部分q_length字节)
 * \param signature_length size_t* 输入为缓冲区容量,输出为签名长度
 * \return bool 是否成功
 *
 */
bool hdsa_sign_message_ex(hdsa_context_t *ctx,hdsa_hash_algorithm_t hash,const hdsa_key_t *key,const uint8_t *message,size_t message_length,uint8_t *signature,size_t *signature_length);

/** \brief DSA验签(消息)
 *
 * \param ctx hdsa_context_t* 上下文
 * \param hash hdsa_hash_algorithm_t 摘要算法
 * \param key const hdsa_key_t* 密钥(需要p,q,g,y)
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param signature const uint8_t* 签名(r||s,每部分q_length字节)
 * \param signature_length size_t 签名长度
 * \return bool 是否验证通过
 *
 */
bool hdsa_verify_message(hdsa_context_t *ctx,hdsa_hash_algorithm_t hash,const hdsa_key_t *key,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length);

/** \brief 将r||s签名转换为DER编码
 *
 * \param signature const uint8_t* 签名(r||s)
 * \param signature_length size_t 签名长度
 * \param der uint8_t* DER输出
 * \param der_length size_t* DER长度
 * \return bool 是否成功
 *
 */
bool hdsa_signature_to_der(const uint8_t *signature,size_t signature_length,uint8_t *der,size_t *der_length);

/** \brief 将DER编码签名转换为r||s
 *
 * \param der const uint8_t* DER编码
 * \param der_length size_t DER长度
 * \param signature uint8_t* 签名(r||s)
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 *
 */
bool hdsa_signature_from_der(const uint8_t *der,size_t der_length,uint8_t *signature,size_t *signature_length);


/** \brief 获取hdsa上下文所需缓冲区大小 */
size_t hdsa_context_size(void);

/** \brief 获取hdsa上下文所需缓冲区对齐 */
size_t hdsa_context_alignment(void);

/** \brief 在用户缓冲区中初始化hdsa上下文 */
hdsa_context_t *hdsa_context_init(void *buffer,size_t buffer_size);

/** \brief 反初始化hdsa上下文 */
void hdsa_context_deinit(hdsa_context_t *ctx);

/** \brief 创建hdsa上下文 */
hdsa_context_t *hdsa_context_create(void);

/** \brief 释放hdsa上下文 */
void hdsa_context_destroy(hdsa_context_t *ctx);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HDSA_API_H__
