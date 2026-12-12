/***************************************************************
 * Name:      hblake2.h
 * Purpose:   声明BLAKE2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HBLAKE2_H__
#define __HBLAKE2_H__
#include "stdint.h"
#include "stdbool.h"
#include "string.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HBLAKE2B_BLOCK_SIZE 128
#define HBLAKE2B_MAX_OUTPUT_SIZE 64
#define HBLAKE2S_BLOCK_SIZE 64
#define HBLAKE2S_MAX_OUTPUT_SIZE 32

typedef uint8_t hblake2b_t[HBLAKE2B_MAX_OUTPUT_SIZE];
typedef uint8_t hblake2s_t[HBLAKE2S_MAX_OUTPUT_SIZE];

typedef struct hblake2b_context hblake2b_context_t;
struct hblake2b_context
{
    uint64_t h[8];
    uint64_t t[2];
    uint8_t buffer[HBLAKE2B_BLOCK_SIZE];
    size_t buffer_length;
    size_t output_length;
};

typedef struct hblake2s_context hblake2s_context_t;
struct hblake2s_context
{
    uint32_t h[8];
    uint32_t t[2];
    uint8_t buffer[HBLAKE2S_BLOCK_SIZE];
    size_t buffer_length;
    size_t output_length;
};

/** \brief BLAKE2b初始化
 *
 * \param ctx hblake2b_context_t* 上下文
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2B_MAX_OUTPUT_SIZE，并决定后续finish的输出长度
 * \return int 0=未出错
 *
 */
int hblake2b_starts(hblake2b_context_t *ctx,size_t output_length);

/** \brief 带密钥的BLAKE2b初始化（RFC 7693）
 *
 * \param ctx hblake2b_context_t* 上下文
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2B_MAX_OUTPUT_SIZE
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度，范围为0~HBLAKE2B_MAX_OUTPUT_SIZE
 * \return int 0=未出错
 *
 */
int hblake2b_starts_key(hblake2b_context_t *ctx,size_t output_length,const uint8_t *key,size_t key_length);

/** \brief BLAKE2b更新
 *
 * \param ctx hblake2b_context_t* 上下文
 * \param input const uint8_t* 输入数据
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hblake2b_update(hblake2b_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief BLAKE2b完成
 *
 * \param ctx hblake2b_context_t* 上下文
 * \param output uint8_t* 输出缓冲区
 * \param output_length size_t 输出长度，必须等于初始化时指定的摘要长度
 * \return int 0=未出错，摘要长度不匹配时返回-1
 *
 */
int hblake2b_finish(hblake2b_context_t *ctx,uint8_t *output,size_t output_length);

/** \brief BLAKE2b计算
 *
 * \param input const uint8_t* 输入数据
 * \param ilen size_t 输入数据长度
 * \param output uint8_t* 输出缓冲区
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2B_MAX_OUTPUT_SIZE
 * \return int 0=未出错
 *
 */
int hblake2b(const uint8_t *input,size_t ilen,uint8_t *output,size_t output_length);

/** \brief 带密钥的BLAKE2b计算（RFC 7693）
 *
 * \param input const uint8_t* 输入数据
 * \param ilen size_t 输入数据长度
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度，范围为0~HBLAKE2B_MAX_OUTPUT_SIZE
 * \param output uint8_t* 输出缓冲区
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2B_MAX_OUTPUT_SIZE
 * \return int 0=未出错
 *
 */
int hblake2b_keyed(const uint8_t *input,size_t ilen,const uint8_t *key,size_t key_length,uint8_t *output,size_t output_length);

/** \brief BLAKE2s初始化
 *
 * \param ctx hblake2s_context_t* 上下文
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2S_MAX_OUTPUT_SIZE，并决定后续finish的输出长度
 * \return int 0=未出错
 *
 */
int hblake2s_starts(hblake2s_context_t *ctx,size_t output_length);

/** \brief 带密钥的BLAKE2s初始化（RFC 7693）
 *
 * \param ctx hblake2s_context_t* 上下文
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2S_MAX_OUTPUT_SIZE
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度，范围为0~HBLAKE2S_MAX_OUTPUT_SIZE
 * \return int 0=未出错
 *
 */
int hblake2s_starts_key(hblake2s_context_t *ctx,size_t output_length,const uint8_t *key,size_t key_length);

/** \brief BLAKE2s更新
 *
 * \param ctx hblake2s_context_t* 上下文
 * \param input const uint8_t* 输入数据
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hblake2s_update(hblake2s_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief BLAKE2s完成
 *
 * \param ctx hblake2s_context_t* 上下文
 * \param output uint8_t* 输出缓冲区
 * \param output_length size_t 输出长度，必须等于初始化时指定的摘要长度
 * \return int 0=未出错，摘要长度不匹配时返回-1
 *
 */
int hblake2s_finish(hblake2s_context_t *ctx,uint8_t *output,size_t output_length);

/** \brief BLAKE2s计算
 *
 * \param input const uint8_t* 输入数据
 * \param ilen size_t 输入数据长度
 * \param output uint8_t* 输出缓冲区
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2S_MAX_OUTPUT_SIZE
 * \return int 0=未出错
 *
 */
int hblake2s(const uint8_t *input,size_t ilen,uint8_t *output,size_t output_length);

/** \brief 带密钥的BLAKE2s计算（RFC 7693）
 *
 * \param input const uint8_t* 输入数据
 * \param ilen size_t 输入数据长度
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度，范围为0~HBLAKE2S_MAX_OUTPUT_SIZE
 * \param output uint8_t* 输出缓冲区
 * \param output_length size_t 摘要长度，范围为1~HBLAKE2S_MAX_OUTPUT_SIZE
 * \return int 0=未出错
 *
 */
int hblake2s_keyed(const uint8_t *input,size_t ilen,const uint8_t *key,size_t key_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HBLAKE2_H__
