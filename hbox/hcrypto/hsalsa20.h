/***************************************************************
 * Name:      hsalsa20.h
 * Purpose:   声明hsalsa20接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSALSA20_H__
#define __HSALSA20_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HSALSA20_KEY_SIZE 32
#define HSALSA20_NONCE_SIZE 8
#define HSALSA20_BLOCK_SIZE 64

typedef struct hsalsa20_context hsalsa20_context_t;
struct hsalsa20_context
{
    uint32_t state[16];
    uint8_t keystream8[HSALSA20_BLOCK_SIZE];
    size_t keystream_bytes_used;
};

/** \brief 设置密钥(初始化上下文，加解密之前需再调用hsalsa20_starts)
 *
 * \param ctx hsalsa20_context_t* 上下文
 * \param key const uint8_t[32] 密钥
 * \return int 0=成功
 */
int hsalsa20_setkey(hsalsa20_context_t *ctx,const uint8_t key[HSALSA20_KEY_SIZE]);

/** \brief 设置随机数与计数器初值(之前必须调用hsalsa20_setkey)
 *
 * \param ctx hsalsa20_context_t* 上下文
 * \param nonce const uint8_t[8] 随机数
 * \param counter uint64_t 计数器初值(64位，按标准低32位在前)
 * \return int 0=成功
 */
int hsalsa20_starts(hsalsa20_context_t *ctx,const uint8_t nonce[HSALSA20_NONCE_SIZE],uint64_t counter);

/** \brief 更新(加解密)
 *
 * \param ctx hsalsa20_context_t* 上下文
 * \param length size_t 加解密长度
 * \param input const uint8_t * 输入
 * \param output uint8_t * 输出
 * \return int 0=成功
 */
int hsalsa20_update(hsalsa20_context_t *ctx,size_t length,const uint8_t *input,uint8_t *output);

/** \brief 一次性加解密
 *
 * \param key const uint8_t[32] 密钥
 * \param nonce const uint8_t[8] 随机数
 * \param counter uint64_t 计数器初值
 * \param length size_t 加解密长度
 * \param input const uint8_t* 输入
 * \param output uint8_t* 输出
 * \return int 0=成功
 */
int hsalsa20_crypt(const uint8_t key[HSALSA20_KEY_SIZE],const uint8_t nonce[HSALSA20_NONCE_SIZE],uint64_t counter,size_t length,const uint8_t *input,uint8_t *output);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSALSA20_H__
