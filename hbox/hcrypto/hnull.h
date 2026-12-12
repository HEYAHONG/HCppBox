/***************************************************************
 * Name:      hnull.h
 * Purpose:   声明hnull接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HNULL_H__
#define __HNULL_H__
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * NULL密码（兼容OpenSSL NULL cipher）：不做任何变换，直接将输入复制到输出。
 * 不包含密钥与IV，长度任意。
 */

#define HNULL_BLOCK_SIZE    1
#define HNULL_KEY_SIZE      0

/** \brief NULL密码加密（直接复制）
 *
 * \param in const uint8_t* 输入数据，length为0时可为NULL
 * \param out uint8_t* 输出数据，length为0时可为NULL，允许与in相同
 * \param length size_t 数据长度
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hnull_encrypt(const uint8_t *in,uint8_t *out,size_t length);

/** \brief NULL密码解密（直接复制）
 *
 * \param in const uint8_t* 输入数据，length为0时可为NULL
 * \param out uint8_t* 输出数据，length为0时可为NULL，允许与in相同
 * \param length size_t 数据长度
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hnull_decrypt(const uint8_t *in,uint8_t *out,size_t length);

/*
 * NULL摘要（兼容OpenSSL NULL digest）：丢弃所有输入，输出长度固定为0。
 */

#define HNULL_DIGEST_SIZE   0

typedef struct hnull_digest_context hnull_digest_context_t;
struct hnull_digest_context
{
    uint64_t total;
};

/** \brief NULL摘要 开始
 *
 * \param ctx hnull_digest_context_t* NULL摘要上下文指针
 * \return int 0=未出错
 *
 */
int hnull_digest_starts(hnull_digest_context_t *ctx);

/** \brief NULL摘要 更新（仅累计输入长度，不保存数据）
 *
 * \param ctx hnull_digest_context_t* NULL摘要上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hnull_digest_update(hnull_digest_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief NULL摘要 完成（不输出任何字节）
 *
 * \param ctx hnull_digest_context_t* NULL摘要上下文指针
 * \return int 0=未出错
 *
 */
int hnull_digest_finish(hnull_digest_context_t *ctx);

/** \brief NULL摘要计算（不输出任何字节）
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hnull_digest(const uint8_t *input,size_t ilen);

#ifdef __cplusplus
}
#endif
#endif
