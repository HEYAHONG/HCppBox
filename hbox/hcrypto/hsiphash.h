/***************************************************************
 * Name:      hsiphash.h
 * Purpose:   声明hsiphash接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSIPHASH_H__
#define __HSIPHASH_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

/*
 * 本文件提供SipHash-2-4（默认）与SipHash-1-3消息认证功能，
 * 密钥长度为128位，输出64位标签。
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HSIPHASH_KEY_SIZE 16
#define HSIPHASH_BLOCK_SIZE 8
#define HSIPHASH_TAG_SIZE 8

typedef uint8_t hsiphash_key_t[HSIPHASH_KEY_SIZE];
typedef uint8_t hsiphash_tag_t[HSIPHASH_TAG_SIZE];

typedef struct hsiphash_context hsiphash_context_t;
struct hsiphash_context
{
    uint64_t v[4];                          /**< SipHash状态 */
    uint8_t buffer[HSIPHASH_BLOCK_SIZE];    /**< 未处理完的分组 */
    size_t used;                            /**< 未处理完的分组字节数 */
    uint64_t total;                         /**< 已处理的消息字节数 */
    unsigned int c_rounds;                  /**< 压缩轮数 */
    unsigned int d_rounds;                  /**< 终结轮数 */
    bool initialized;                       /**< 是否已初始化 */
};

/** \brief SipHash-2-4起始
 *
 * \param ctx hsiphash_context_t* SipHash上下文
 * \param key const uint8_t* 128位密钥
 * \return int 0=未出错
 *
 */
int hsiphash_starts(hsiphash_context_t *ctx,const uint8_t *key);

/** \brief SipHash-2-4更新
 *
 * \param ctx hsiphash_context_t* SipHash上下文
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \return int 0=未出错
 *
 */
int hsiphash_update(hsiphash_context_t *ctx,const uint8_t *message,size_t message_len);

/** \brief SipHash-2-4完成
 *
 * \param ctx hsiphash_context_t* SipHash上下文，完成后上下文被清零
 * \param tag hsiphash_tag_t 消息认证码（小端字节序）
 * \return int 0=未出错
 *
 */
int hsiphash_finish(hsiphash_context_t *ctx,hsiphash_tag_t tag);

/** \brief SipHash-2-4计算
 *
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \param key const uint8_t* 128位密钥
 * \param tag hsiphash_tag_t 消息认证码（小端字节序）
 * \return int 0=未出错
 *
 */
int hsiphash(const uint8_t *message,size_t message_len,const uint8_t *key,hsiphash_tag_t tag);

/** \brief SipHash-1-3起始
 *
 * \param ctx hsiphash_context_t* SipHash上下文
 * \param key const uint8_t* 128位密钥
 * \return int 0=未出错
 *
 */
int hsiphash13_starts(hsiphash_context_t *ctx,const uint8_t *key);

/** \brief SipHash-1-3更新
 *
 * \param ctx hsiphash_context_t* SipHash上下文
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \return int 0=未出错
 *
 */
int hsiphash13_update(hsiphash_context_t *ctx,const uint8_t *message,size_t message_len);

/** \brief SipHash-1-3完成
 *
 * \param ctx hsiphash_context_t* SipHash上下文，完成后上下文被清零
 * \param tag hsiphash_tag_t 消息认证码（小端字节序）
 * \return int 0=未出错
 *
 */
int hsiphash13_finish(hsiphash_context_t *ctx,hsiphash_tag_t tag);

/** \brief SipHash-1-3计算
 *
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \param key const uint8_t* 128位密钥
 * \param tag hsiphash_tag_t 消息认证码（小端字节序）
 * \return int 0=未出错
 *
 */
int hsiphash13(const uint8_t *message,size_t message_len,const uint8_t *key,hsiphash_tag_t tag);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HSIPHASH_H__
