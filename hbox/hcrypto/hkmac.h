/***************************************************************
 * Name:      hkmac.h
 * Purpose:   声明hkmac接口（NIST SP 800-185）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HKMAC_H__
#define __HKMAC_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hcshake.h"

/*
 * 本文件提供NIST SP 800-185 KMAC128/KMAC256消息认证功能，
 * 支持自定义字符串（customization string）。
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hkmac_context hkmac_context_t;
struct hkmac_context
{
    hcshake_context_t cshake;               /**< cSHAKE上下文 */
    size_t rate;                            /**< 速率（字节） */
    bool started;                           /**< 是否已初始化 */
};

/** \brief KMAC128起始
 *
 * \param ctx hkmac_context_t* KMAC上下文
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度
 * \return int 0=未出错
 *
 */
int hkmac128_starts(hkmac_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *custom,size_t custom_length);

/** \brief KMAC128更新
 *
 * \param ctx hkmac_context_t* KMAC上下文
 * \param input const uint8_t* 输入数据，input_length为0时可为NULL
 * \param input_length size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hkmac128_update(hkmac_context_t *ctx,const uint8_t *input,size_t input_length);

/** \brief KMAC128完成
 *
 * \param ctx hkmac_context_t* KMAC上下文，完成后上下文被清零
 * \param output uint8_t* 输出数据，output_length为0时可为NULL
 * \param output_length size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkmac128_finish(hkmac_context_t *ctx,uint8_t *output,size_t output_length);

/** \brief KMAC128计算
 *
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度
 * \param input const uint8_t* 输入数据，input_length为0时可为NULL
 * \param input_length size_t 输入数据长度
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度
 * \param output uint8_t* 输出数据，output_length为0时可为NULL
 * \param output_length size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkmac128(const uint8_t *key,size_t key_length,const uint8_t *input,size_t input_length,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t output_length);

/** \brief KMAC256起始
 *
 * \param ctx hkmac_context_t* KMAC上下文
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度
 * \return int 0=未出错
 *
 */
int hkmac256_starts(hkmac_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *custom,size_t custom_length);

/** \brief KMAC256更新
 *
 * \param ctx hkmac_context_t* KMAC上下文
 * \param input const uint8_t* 输入数据，input_length为0时可为NULL
 * \param input_length size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hkmac256_update(hkmac_context_t *ctx,const uint8_t *input,size_t input_length);

/** \brief KMAC256完成
 *
 * \param ctx hkmac_context_t* KMAC上下文，完成后上下文被清零
 * \param output uint8_t* 输出数据，output_length为0时可为NULL
 * \param output_length size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkmac256_finish(hkmac_context_t *ctx,uint8_t *output,size_t output_length);

/** \brief KMAC256计算
 *
 * \param key const uint8_t* 密钥，key_length为0时可为NULL
 * \param key_length size_t 密钥长度
 * \param input const uint8_t* 输入数据，input_length为0时可为NULL
 * \param input_length size_t 输入数据长度
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度
 * \param output uint8_t* 输出数据，output_length为0时可为NULL
 * \param output_length size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkmac256(const uint8_t *key,size_t key_length,const uint8_t *input,size_t input_length,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HKMAC_H__
