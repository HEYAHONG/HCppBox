/***************************************************************
 * Name:      hed448.h
 * Purpose:   声明hed448接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HED448_H__
#define __HED448_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "../hbignum.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HED448_SECRET_KEY_SIZE      (57)
#define HED448_PUBLIC_KEY_SIZE      (57)
#define HED448_SIGNATURE_SIZE       (114)
#define HED448_CONTEXT_MAX_SIZE     (255)

typedef huint896_t hed448_fe_t;

typedef struct
{
    hed448_fe_t x;
    hed448_fe_t y;
    hed448_fe_t z;
    hed448_fe_t t;
}   hed448_point_t;

typedef struct
{
    hed448_point_t  points[4];
    huint1024_t     scalars[4];
    uint8_t         encoded[2][HED448_PUBLIC_KEY_SIZE];
}   hed448_context_t;

typedef uint8_t hed448_secret_key_t[HED448_SECRET_KEY_SIZE];
typedef uint8_t hed448_public_key_t[HED448_PUBLIC_KEY_SIZE];
typedef uint8_t hed448_signature_t[HED448_SIGNATURE_SIZE];

/** \brief 生成Ed448私钥
 *
 * \param secret hed448_secret_key_t 私钥
 *
 */
void hed448_sec_generate(hed448_secret_key_t secret);

/** \brief 生成Ed448私钥(可返回失败)
 *
 * \param secret hed448_secret_key_t 私钥
 * \return bool 是否成功,失败时secret被清零
 *
 */
bool hed448_sec_generate_ex(hed448_secret_key_t secret);

/** \brief 由Ed448私钥计算公钥
 *
 * \param ctx hed448_context_t* 上下文
 * \param pub hed448_public_key_t 公钥
 * \param secret const hed448_secret_key_t 私钥
 *
 */
void hed448_sec_to_pub(hed448_context_t *ctx,hed448_public_key_t pub,const hed448_secret_key_t secret);

/** \brief Ed448签名(空上下文)
 *
 * \param ctx hed448_context_t* 上下文
 * \param signature hed448_signature_t 签名
 * \param pub const hed448_public_key_t 公钥
 * \param secret const hed448_secret_key_t 私钥
 * \param message const void* 消息
 * \param len size_t 消息长度
 *
 */
void hed448_sign(hed448_context_t *ctx,hed448_signature_t signature,const hed448_public_key_t pub,const hed448_secret_key_t secret,const void *message,size_t len);

/** \brief Ed448验签(空上下文)
 *
 * \param ctx hed448_context_t* 上下文
 * \param signature const hed448_signature_t 签名
 * \param pub const hed448_public_key_t 公钥
 * \param message const void* 消息
 * \param len size_t 消息长度
 * \return bool 是否验证通过
 *
 */
bool hed448_verify(hed448_context_t *ctx,const hed448_signature_t signature,const hed448_public_key_t pub,const void *message,size_t len);

/** \brief Ed448签名(指定上下文)
 *
 * \param ctx hed448_context_t* 上下文
 * \param signature hed448_signature_t 签名
 * \param pub const hed448_public_key_t 公钥
 * \param secret const hed448_secret_key_t 私钥
 * \param message const void* 消息
 * \param len size_t 消息长度
 * \param context const uint8_t* 上下文
 * \param context_len size_t 上下文长度
 *
 */
void hed448_sign_with_context(hed448_context_t *ctx,hed448_signature_t signature,const hed448_public_key_t pub,const hed448_secret_key_t secret,const void *message,size_t len,const uint8_t *context,size_t context_len);

/** \brief Ed448验签(指定上下文)
 *
 * \param ctx hed448_context_t* 上下文
 * \param signature const hed448_signature_t 签名
 * \param pub const hed448_public_key_t 公钥
 * \param message const void* 消息
 * \param len size_t 消息长度
 * \param context const uint8_t* 上下文
 * \param context_len size_t 上下文长度
 * \return bool 是否验证通过
 *
 */
bool hed448_verify_with_context(hed448_context_t *ctx,const hed448_signature_t signature,const hed448_public_key_t pub,const void *message,size_t len,const uint8_t *context,size_t context_len);

/** \brief Ed448ph签名（dom4(1,context)并对消息做SHAKE256(m,64)预哈希）
 *
 * \param ctx hed448_context_t* 上下文
 * \param signature hed448_signature_t 签名
 * \param pub const hed448_public_key_t 公钥
 * \param secret const hed448_secret_key_t 私钥
 * \param message const void* 消息，len为0时可为NULL
 * \param len size_t 消息长度
 * \param context const uint8_t* 上下文，context_len为0时可为NULL
 * \param context_len size_t 上下文长度
 * \return bool 是否成功
 *
 */
bool hed448_sign_ph(hed448_context_t *ctx,hed448_signature_t signature,const hed448_public_key_t pub,const hed448_secret_key_t secret,const void *message,size_t len,const uint8_t *context,size_t context_len);

/** \brief Ed448ph验签
 *
 * \param ctx hed448_context_t* 上下文
 * \param signature const hed448_signature_t 签名
 * \param pub const hed448_public_key_t 公钥
 * \param message const void* 消息，len为0时可为NULL
 * \param len size_t 消息长度
 * \param context const uint8_t* 上下文，context_len为0时可为NULL
 * \param context_len size_t 上下文长度
 * \return bool 是否验证通过
 *
 */
bool hed448_verify_ph(hed448_context_t *ctx,const hed448_signature_t signature,const hed448_public_key_t pub,const void *message,size_t len,const uint8_t *context,size_t context_len);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HED448_H__
