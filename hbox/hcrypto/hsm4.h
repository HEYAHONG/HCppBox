/***************************************************************
 * Name:      hsm4.h
 * Purpose:   声明hsm4接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSM4_H__
#define __HSM4_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stdlib.h"
#include "string.h"
#include "stdbool.h"

/*
 * 本文件提供简易的SM4加密解密功能。
 *
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HSM4_BLOCK_SIZE
/*
 * SM4是分组加密算法，一个块的大小为16字节
 */
#define HSM4_BLOCK_SIZE 16
#endif // HSM4_BLOCK_SIZE

typedef struct hsm4_key hsm4_key_t;
struct hsm4_key
{
    uint32_t rkey[32];
    uint8_t user_key[HSM4_BLOCK_SIZE];      /**< 原始密钥，用于导出PEM等 */
};

/** \brief sm4初始化加密密钥
 *
 * \param userKey const uint8_t* 密钥数据(16字节)
 * \param key hsm4_key_t* 密钥
 * \return int 0等于成功
 *
 */
int hsm4_set_encrypt_key(const uint8_t *userKey,hsm4_key_t *key);

/** \brief sm4初始化解密密钥
 *
 * \param userKey const uint8_t* 密钥数据(16字节)
 * \param key hsm4_key_t* 密钥
 * \return int 0等于成功
 *
 */
int hsm4_set_decrypt_key(const uint8_t *userKey, hsm4_key_t *key);

/** \brief sm4加密单个分组（16字节）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param key const hsm4_key_t* 加密密钥
 *
 */
void hsm4_encrypt(const uint8_t *in, uint8_t *out,const hsm4_key_t *key);

/** \brief sm4解密单个分组（16字节）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param key const hsm4_key_t* 解密密钥
 *
 */
void hsm4_decrypt(const uint8_t *in, uint8_t *out,const hsm4_key_t *key);


/** \brief sm4 cbc加密
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t*  输出数据
 * \param length const size_t 数据长度（输入输出数据长度一致）
 * \param key const hsm4_key_t* 加密密钥
 * \param ivec uint8_t* 初始向量（长度为16字节），必须可读写
 * \param enc bool 是否为加密
 *
 * \note in与out可以相同（支持原地加解密）。
 */
void hsm4_cbc_encrypt(const uint8_t *in, uint8_t *out,const size_t length, const hsm4_key_t *key, uint8_t *ivec, bool enc);

/** \brief sm4 ctr加解密（计数器按大端递增，支持任意长度）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const hsm4_key_t* 加密密钥
 * \param ivec uint8_t* 16字节计数器，必须可读写
 *
 */
void hsm4_ctr_crypt(const uint8_t *in, uint8_t *out,const size_t length, const hsm4_key_t *key, uint8_t *ivec);

/** \brief sm4 ctr加解密（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const hsm4_key_t* 加密密钥
 * \param ivec uint8_t* 16字节计数器，必须可读写
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hsm4_ctr_crypt_ex(const uint8_t *in, uint8_t *out,const size_t length, const hsm4_key_t *key, uint8_t *ivec);

/** \brief sm4 cfb128加解密（支持任意长度与流式状态）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const hsm4_key_t* 加密密钥
 * \param ivec uint8_t* 16字节反馈向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 * \param enc bool 是否为加密
 *
 */
void hsm4_cfb128_encrypt(const uint8_t *in, uint8_t *out,const size_t length, const hsm4_key_t *key, uint8_t *ivec, size_t *num, bool enc);

/** \brief sm4 cfb128加解密（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const hsm4_key_t* 加密密钥
 * \param ivec uint8_t* 16字节反馈向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 * \param enc bool 是否为加密
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hsm4_cfb128_encrypt_ex(const uint8_t *in, uint8_t *out,const size_t length, const hsm4_key_t *key, uint8_t *ivec, size_t *num, bool enc);

/** \brief sm4 ofb加解密（支持任意长度与流式状态）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const hsm4_key_t* 加密密钥
 * \param ivec uint8_t* 16字节密钥流向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 *
 */
void hsm4_ofb_encrypt(const uint8_t *in, uint8_t *out,const size_t length, const hsm4_key_t *key, uint8_t *ivec, size_t *num);

/** \brief sm4 ofb加解密（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const hsm4_key_t* 加密密钥
 * \param ivec uint8_t* 16字节密钥流向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hsm4_ofb_encrypt_ex(const uint8_t *in, uint8_t *out,const size_t length, const hsm4_key_t *key, uint8_t *ivec, size_t *num);

typedef struct hsm4_gcm_context hsm4_gcm_context_t;
struct hsm4_gcm_context
{
    hsm4_key_t key;                         /**< SM4加密密钥 */
    uint8_t h[16];                          /**< GHASH子密钥 */
    bool key_set;                           /**< 是否已成功设置密钥 */
};

/** \brief SM4-GCM初始化密钥
 *
 * \param ctx hsm4_gcm_context_t* GCM上下文
 * \param userKey const uint8_t* 16字节密钥
 * \return int 0表示成功
 *
 */
int hsm4_gcm_set_key(hsm4_gcm_context_t *ctx,const uint8_t *userKey);

/** \brief SM4-GCM加密
 *
 * \param ctx const hsm4_gcm_context_t* GCM上下文
 * \param iv const uint8_t* IV
 * \param iv_length size_t IV长度
 * \param aad const uint8_t* AAD
 * \param aad_length size_t AAD长度
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文
 * \param tag uint8_t[16] 认证标签
 * \return bool 是否成功
 *
 */
bool hsm4_gcm_encrypt(const hsm4_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[16]);

/** \brief SM4-GCM解密
 *
 * \param ctx const hsm4_gcm_context_t* GCM上下文
 * \param iv const uint8_t* IV
 * \param iv_length size_t IV长度
 * \param aad const uint8_t* AAD
 * \param aad_length size_t AAD长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t[16] 认证标签
 * \param out uint8_t* 明文
 * \return bool 标签校验是否通过
 *
 */
bool hsm4_gcm_decrypt(const hsm4_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[16],uint8_t *out);

typedef struct hsm4_ccm_context hsm4_ccm_context_t;
struct hsm4_ccm_context
{
    hsm4_key_t key;                         /**< SM4加密密钥 */
    size_t tag_length;                      /**< 标签长度 */
    bool key_set;                           /**< 是否已成功设置密钥 */
};

/** \brief SM4-CCM初始化密钥
 *
 * \param ctx hsm4_ccm_context_t* CCM上下文
 * \param userKey const uint8_t* 16字节密钥
 * \param tag_length size_t 标签长度（4~16，偶数）
 * \return int 0表示成功
 *
 */
int hsm4_ccm_set_key(hsm4_ccm_context_t *ctx,const uint8_t *userKey,const size_t tag_length);

/** \brief SM4-CCM加密
 *
 * \param ctx const hsm4_ccm_context_t* CCM上下文
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度（7~13）
 * \param aad const uint8_t* AAD
 * \param aad_length size_t AAD长度
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文
 * \param tag uint8_t* 认证标签
 * \return bool 是否成功
 *
 */
bool hsm4_ccm_encrypt(const hsm4_ccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag);

/** \brief SM4-CCM解密
 *
 * \param ctx const hsm4_ccm_context_t* CCM上下文
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度
 * \param aad const uint8_t* AAD
 * \param aad_length size_t AAD长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t* 认证标签
 * \param out uint8_t* 明文
 * \return bool 标签校验是否通过
 *
 */
bool hsm4_ccm_decrypt(const hsm4_ccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out);

typedef struct hsm4_xts_context hsm4_xts_context_t;
struct hsm4_xts_context
{
    hsm4_key_t key1;                        /**< 数据密钥K1加密密钥 */
    hsm4_key_t key1_dec;                    /**< 数据密钥K1解密密钥 */
    hsm4_key_t key2;                        /**< tweak密钥K2 */
    bool key_set;                           /**< 是否已成功设置密钥 */
};

/** \brief SM4-XTS初始化密钥（IEEE P1619）
 *
 * userKey按K1||K2排列，长度为32字节。
 *
 * \param ctx hsm4_xts_context_t* XTS上下文
 * \param userKey const uint8_t* 32字节双密钥
 * \return int 0表示成功
 *
 */
int hsm4_xts_set_key(hsm4_xts_context_t *ctx,const uint8_t *userKey);

/** \brief SM4-XTS加密单个数据单元
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度（不小于16）
 * \param ctx const hsm4_xts_context_t* XTS上下文
 * \param tweak const uint8_t[16] 16字节tweak
 * \return int 0表示成功
 *
 */
int hsm4_xts_encrypt(const uint8_t *in,uint8_t *out,const size_t length,const hsm4_xts_context_t *ctx,const uint8_t tweak[16]);

/** \brief SM4-XTS解密单个数据单元
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度（不小于16）
 * \param ctx const hsm4_xts_context_t* XTS上下文
 * \param tweak const uint8_t[16] 16字节tweak
 * \return int 0表示成功
 *
 */
int hsm4_xts_decrypt(const uint8_t *in,uint8_t *out,const size_t length,const hsm4_xts_context_t *ctx,const uint8_t tweak[16]);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HSM4_H__
