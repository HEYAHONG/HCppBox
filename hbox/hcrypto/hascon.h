/***************************************************************
 * Name:      hascon.h
 * Purpose:   声明hascon接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HASCON_H__
#define __HASCON_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * ASCON-AEAD128（NIST SP 800-232，兼容OpenSSL ascon-aead128）。
 * 密钥、nonce与标签均为16字节，支持任意长度的AAD与明文/密文。
 */

#define HASCON_AEAD128_KEY_SIZE     16
#define HASCON_AEAD128_NONCE_SIZE   16
#define HASCON_AEAD128_TAG_SIZE     16
#define HASCON_AEAD128_BLOCK_SIZE   16

typedef struct
{
    uint64_t key[2];
    bool key_set;
}   hascon_aead128_context_t;

/** \brief 设置ASCON-AEAD128密钥
 *
 * \param ctx hascon_aead128_context_t* 上下文
 * \param key const uint8_t[HASCON_AEAD128_KEY_SIZE] 16字节密钥
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hascon_aead128_set_key(hascon_aead128_context_t *ctx,const uint8_t key[HASCON_AEAD128_KEY_SIZE]);

/** \brief ASCON-AEAD128加密
 *
 * \param ctx const hascon_aead128_context_t* 上下文
 * \param nonce const uint8_t[HASCON_AEAD128_NONCE_SIZE] 16字节nonce
 * \param aad const uint8_t* 附加认证数据，aad_length为0时可为NULL
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 明文，length为0时可为NULL
 * \param length size_t 明文长度
 * \param out uint8_t* 密文，length为0时可为NULL，允许与in相同
 * \param tag uint8_t[HASCON_AEAD128_TAG_SIZE] 认证标签
 * \return bool 是否成功
 *
 */
bool hascon_aead128_encrypt(const hascon_aead128_context_t *ctx,const uint8_t nonce[HASCON_AEAD128_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HASCON_AEAD128_TAG_SIZE]);

/** \brief ASCON-AEAD128解密并校验
 *
 * \param ctx const hascon_aead128_context_t* 上下文
 * \param nonce const uint8_t[HASCON_AEAD128_NONCE_SIZE] 16字节nonce
 * \param aad const uint8_t* 附加认证数据，aad_length为0时可为NULL
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 密文，length为0时可为NULL
 * \param length size_t 密文长度
 * \param tag const uint8_t[HASCON_AEAD128_TAG_SIZE] 认证标签
 * \param out uint8_t* 明文，length为0时可为NULL，允许与in相同
 * \return bool 标签校验是否通过并成功解密
 *
 */
bool hascon_aead128_decrypt(const hascon_aead128_context_t *ctx,const uint8_t nonce[HASCON_AEAD128_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HASCON_AEAD128_TAG_SIZE],uint8_t *out);

/*
 * ASCON-HASH256（NIST SP 800-232，兼容wolfSSL wc_AsconHash256）。
 * 输出32字节，吸收速率为8字节，置换为p[12]。
 */

#define HASCON_HASH256_SIZE         32
#define HASCON_HASH256_BLOCK_SIZE   8

typedef uint8_t hascon_hash256_t[HASCON_HASH256_SIZE];

typedef struct
{
    uint64_t state[5];
    uint8_t buffer[HASCON_HASH256_BLOCK_SIZE];
    size_t buffer_length;
    bool finalized;     /**< 是否已完成,完成后需重新starts才能复用 */
}   hascon_hash256_context_t;

/** \brief ASCON-HASH256开始
 *
 * \param ctx hascon_hash256_context_t* 上下文
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hascon_hash256_starts(hascon_hash256_context_t *ctx);

/** \brief ASCON-HASH256更新
 *
 * \param ctx hascon_hash256_context_t* 上下文
 * \param data const uint8_t* 输入数据，length为0时可为NULL
 * \param length size_t 输入数据长度
 * \return int 0表示成功，-1表示参数非法或上下文已完成
 *
 * 调用hascon_hash256_finish后上下文进入已完成状态，需重新调用
 * hascon_hash256_starts才能复用。
 */
int hascon_hash256_update(hascon_hash256_context_t *ctx,const uint8_t *data,size_t length);

/** \brief ASCON-HASH256完成
 *
 * \param ctx hascon_hash256_context_t* 上下文
 * \param hash hascon_hash256_t 输出32字节摘要
 * \return int 0表示成功，-1表示参数非法或上下文已完成
 *
 * 完成后上下文被清零并标记为已完成，需重新starts才能复用。
 */
int hascon_hash256_finish(hascon_hash256_context_t *ctx,hascon_hash256_t hash);

/** \brief ASCON-HASH256一次性计算
 *
 * \param data const uint8_t* 输入数据，length为0时可为NULL
 * \param length size_t 输入数据长度
 * \param hash hascon_hash256_t 输出32字节摘要
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hascon_hash256(const uint8_t *data,size_t length,hascon_hash256_t hash);

#ifdef __cplusplus
}
#endif
#endif
