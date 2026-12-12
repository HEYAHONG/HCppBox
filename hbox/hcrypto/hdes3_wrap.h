/***************************************************************
 * Name:      hdes3_wrap.h
 * Purpose:   声明hdes3_wrap接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HDES3_WRAP_H__
#define __HDES3_WRAP_H__
#include "stdint.h"
#include "stddef.h"
#include "hdes.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * 3DES密钥封装（RFC 3217，兼容OpenSSL DES-EDE3-WRAP）。
 * 封装结果长度为明文长度加HDES3_WRAP_OVERHEAD，明文长度必须是8字节整数倍。
 */

#define HDES3_WRAP_IV_SIZE      HDES_BLOCK_SIZE
#define HDES3_WRAP_OVERHEAD     (HDES3_WRAP_IV_SIZE*2)

typedef struct
{
    hdes3_key_t key;
}   hdes3_wrap_context_t;

/** \brief 设置3DES封装密钥
 *
 * \param ctx hdes3_wrap_context_t* 上下文
 * \param key const uint8_t[HDES3_KEY_SIZE] 24字节DES-EDE3密钥
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hdes3_wrap_set_key(hdes3_wrap_context_t *ctx,const uint8_t key[HDES3_KEY_SIZE]);

/** \brief 使用指定IV封装密钥
 *
 * \param ctx const hdes3_wrap_context_t* 上下文
 * \param iv const uint8_t[HDES3_WRAP_IV_SIZE] 8字节初始向量
 * \param in const uint8_t* 待封装数据
 * \param in_length size_t 待封装数据长度，必须大于0且为8的整数倍
 * \param out uint8_t* 封装结果，长度至少为in_length+HDES3_WRAP_OVERHEAD
 * \param out_size size_t 输出缓冲区长度
 * \param out_length size_t* 输出实际长度
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hdes3_wrap_encrypt(const hdes3_wrap_context_t *ctx,const uint8_t iv[HDES3_WRAP_IV_SIZE],const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length);

/** \brief 使用随机IV封装密钥
 *
 * 随机IV由系统随机源生成。
 *
 * \param ctx const hdes3_wrap_context_t* 上下文
 * \param in const uint8_t* 待封装数据
 * \param in_length size_t 待封装数据长度，必须大于0且为8的整数倍
 * \param out uint8_t* 封装结果，长度至少为in_length+HDES3_WRAP_OVERHEAD
 * \param out_size size_t 输出缓冲区长度
 * \param out_length size_t* 输出实际长度
 * \return int 0表示成功，-1表示参数非法或随机源失败
 *
 */
int hdes3_wrap_encrypt_rand(const hdes3_wrap_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length);

/** \brief 解封密钥并校验SHA-1完整性
 *
 * \param ctx const hdes3_wrap_context_t* 上下文
 * \param in const uint8_t* 封装数据
 * \param in_length size_t 封装数据长度，必须不小于24且为8的整数倍
 * \param out uint8_t* 解封结果，长度至少为in_length-HDES3_WRAP_OVERHEAD
 * \param out_size size_t 输出缓冲区长度
 * \param out_length size_t* 输出实际长度
 * \return int 0表示成功，-1表示参数非法或完整性校验失败
 *
 */
int hdes3_wrap_decrypt(const hdes3_wrap_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length);

#ifdef __cplusplus
}
#endif
#endif
