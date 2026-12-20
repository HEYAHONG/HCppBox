/***************************************************************
 * Name:      hccm.h
 * Purpose:   声明hccm接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCCM_H__
#define __HCCM_H__
#include "stdint.h"
#include "stdlib.h"
#include "stdbool.h"
#include "haes.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * AES-CCM（NIST SP 800-38C）
 *  - 支持AES-128/AES-192/AES-256
 *  - 支持标签长度4~16字节（偶数）
 */

#define HCCM_TAG_SIZE_MIN 4
#define HCCM_TAG_SIZE_MAX 16

typedef struct hccm_context hccm_context_t;
struct hccm_context
{
    haes_key_t key;
    size_t tag_length;
    int bits;
};

/** \brief 初始化AES-CCM密钥
 *
 * \param ctx hccm_context_t* 上下文
 * \param userKey const uint8_t* 密钥
 * \param bits int 128/192/256
 * \param tag_length size_t 标签长度（4~16，偶数）
 * \return int 0表示成功
 */
int hccm_set_key(hccm_context_t *ctx,const uint8_t *userKey,const int bits,const size_t tag_length);

/** \brief AES-CCM加密
 *
 * \param ctx const hccm_context_t* 上下文
 * \param nonce const uint8_t* 随机数（7~13字节）
 * \param nonce_length size_t 随机数长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度（最大4294967295，按RFC 3610编码）
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文
 * \param tag uint8_t* 认证标签（长度为tag_length）
 * \return bool 是否成功
 */
bool hccm_encrypt(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag);

/** \brief AES-CCM解密并校验
 *
 * \param ctx const hccm_context_t* 上下文
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t* 认证标签
 * \param out uint8_t* 明文
 * \return bool 标签校验通过并成功解密
 */
bool hccm_decrypt(const hccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HCCM_H__
