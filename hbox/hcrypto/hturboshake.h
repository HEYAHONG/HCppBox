/***************************************************************
 * Name:      hturboshake.h
 * Purpose:   声明hturboshake接口（RFC 9861）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTURBOSHAKE_H__
#define __HTURBOSHAKE_H__
#include "stdint.h"
#include "stddef.h"
#include "hkeccak.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HTURBOSHAKE_DEFAULT_DOMAIN     0x1FU
#define HTURBOSHAKE128_BLOCK_SIZE      168
#define HTURBOSHAKE256_BLOCK_SIZE      136

/*
 * TurboSHAKE上下文
 */
typedef struct hturboshake_context hturboshake_context_t;
struct hturboshake_context
{
    hkeccak_sponge_t sponge;
};

/** \brief TurboSHAKE128 开始
 *
 * \param ctx hturboshake_context_t* TurboSHAKE上下文指针
 * \param domain unsigned int 域分隔字节（1~127）
 * \return int 0=未出错
 *
 */
int hturboshake128_starts(hturboshake_context_t *ctx,unsigned int domain);

/** \brief TurboSHAKE128 更新
 *
 * \param ctx hturboshake_context_t* TurboSHAKE上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hturboshake128_update(hturboshake_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief TurboSHAKE128 完成
 *
 * \param ctx hturboshake_context_t* TurboSHAKE上下文指针
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hturboshake128_finish(hturboshake_context_t *ctx,uint8_t *output,size_t olen);

/** \brief TurboSHAKE128计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \param domain unsigned int 域分隔字节（1~127）
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hturboshake128(const uint8_t *input,size_t ilen,unsigned int domain,uint8_t *output,size_t olen);

/** \brief TurboSHAKE256 开始
 *
 * \param ctx hturboshake_context_t* TurboSHAKE上下文指针
 * \param domain unsigned int 域分隔字节（1~127）
 * \return int 0=未出错
 *
 */
int hturboshake256_starts(hturboshake_context_t *ctx,unsigned int domain);

/** \brief TurboSHAKE256 更新
 *
 * \param ctx hturboshake_context_t* TurboSHAKE上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hturboshake256_update(hturboshake_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief TurboSHAKE256 完成
 *
 * \param ctx hturboshake_context_t* TurboSHAKE上下文指针
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hturboshake256_finish(hturboshake_context_t *ctx,uint8_t *output,size_t olen);

/** \brief TurboSHAKE256计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \param domain unsigned int 域分隔字节（1~127）
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hturboshake256(const uint8_t *input,size_t ilen,unsigned int domain,uint8_t *output,size_t olen);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HTURBOSHAKE_H__
