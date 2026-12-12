/***************************************************************
 * Name:      hcshake.h
 * Purpose:   声明hcshake接口（NIST SP 800-185）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCSHAKE_H__
#define __HCSHAKE_H__
#include "stdint.h"
#include "stddef.h"
#include "hkeccak.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HCSHAKE128_BLOCK_SIZE   168
#define HCSHAKE256_BLOCK_SIZE   136

/*
 * cSHAKE上下文
 */
typedef struct hcshake_context hcshake_context_t;
struct hcshake_context
{
    hkeccak_sponge_t sponge;
};

/** \brief cSHAKE128 开始
 *
 * \param ctx hcshake_context_t* cSHAKE上下文指针
 * \param n const uint8_t* 函数名N，nlen为0时可为NULL
 * \param nlen size_t 函数名长度
 * \param s const uint8_t* 自定义字符串S，slen为0时可为NULL
 * \param slen size_t 自定义字符串长度
 * \return int 0=未出错
 *
 */
int hcshake128_starts(hcshake_context_t *ctx,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen);

/** \brief cSHAKE128 更新
 *
 * \param ctx hcshake_context_t* cSHAKE上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hcshake128_update(hcshake_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief cSHAKE128 完成
 *
 * \param ctx hcshake_context_t* cSHAKE上下文指针
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hcshake128_finish(hcshake_context_t *ctx,uint8_t *output,size_t olen);

/** \brief cSHAKE128计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \param n const uint8_t* 函数名N，nlen为0时可为NULL
 * \param nlen size_t 函数名长度
 * \param s const uint8_t* 自定义字符串S，slen为0时可为NULL
 * \param slen size_t 自定义字符串长度
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hcshake128(const uint8_t *input,size_t ilen,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen,uint8_t *output,size_t olen);

/** \brief cSHAKE256 开始
 *
 * \param ctx hcshake_context_t* cSHAKE上下文指针
 * \param n const uint8_t* 函数名N，nlen为0时可为NULL
 * \param nlen size_t 函数名长度
 * \param s const uint8_t* 自定义字符串S，slen为0时可为NULL
 * \param slen size_t 自定义字符串长度
 * \return int 0=未出错
 *
 */
int hcshake256_starts(hcshake_context_t *ctx,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen);

/** \brief cSHAKE256 更新
 *
 * \param ctx hcshake_context_t* cSHAKE上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hcshake256_update(hcshake_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief cSHAKE256 完成
 *
 * \param ctx hcshake_context_t* cSHAKE上下文指针
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hcshake256_finish(hcshake_context_t *ctx,uint8_t *output,size_t olen);

/** \brief cSHAKE256计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \param n const uint8_t* 函数名N，nlen为0时可为NULL
 * \param nlen size_t 函数名长度
 * \param s const uint8_t* 自定义字符串S，slen为0时可为NULL
 * \param slen size_t 自定义字符串长度
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hcshake256(const uint8_t *input,size_t ilen,const uint8_t *n,size_t nlen,const uint8_t *s,size_t slen,uint8_t *output,size_t olen);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HCSHAKE_H__
