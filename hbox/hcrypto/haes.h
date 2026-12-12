/***************************************************************
 * Name:      haes.h
 * Purpose:   声明haes接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HAES_H__
#define __HAES_H__
#include "stdint.h"
#include "stdlib.h"
#include "string.h"
#include "stdbool.h"

/*
 * 本文件提供简易的AES加密解密功能。
 *
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HAES_MAXNR
#define HAES_MAXNR      14
#endif // HAES_MAXNR
#ifndef HAES_BLOCK_SIZE
/*
 * AES是分组加密算法，一个块的大小为16字节
 */
#define HAES_BLOCK_SIZE 16
#endif // HAES_BLOCK_SIZE

typedef struct haes_key haes_key_t;
struct haes_key
{
    uint32_t rd_key[4 *(HAES_MAXNR + 1)];
    int rounds;
};

/** \brief aes初始化加密密钥
 *
 * \param userKey const uint8_t* 密钥数据
 * \param bits const int 128/192/256 分别对应aes128、aes192、aes256
 * \param key haes_key_t* 密钥
 * \return int 0等于成功
 *
 */
int haes_set_encrypt_key(const uint8_t *userKey, const int bits,haes_key_t *key);

/** \brief aes初始化解密密钥
 *
 * \param userKey const uint8_t* 密钥数据
 * \param bits const int 128/192/256 分别对应aes128、aes192、aes256
 * \param key haes_key_t* 密钥
 * \return int 0等于成功
 *
 */
int haes_set_decrypt_key(const uint8_t *userKey, const int bits,haes_key_t *key);

/** \brief aes加密单个分组（16字节）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param key const haes_key_t* 加密密钥
 *
 */
void haes_encrypt(const uint8_t *in, uint8_t *out,const haes_key_t *key);

/** \brief aes解密单个分组（16字节）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param key const haes_key_t* 解密密钥
 *
 */
void haes_decrypt(const uint8_t *in, uint8_t *out,const haes_key_t *key);


/** \brief aes cbc加密
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t*  输出数据
 * \param length const size_t 数据长度（输入输出数据长度一致）
 * \param key const haes_key_t* 加密密钥
 * \param ivec uint8_t* 初始向量（长度为16字节），必须可读写
 * \param enc bool 是否为加密
 *
 */
void haes_cbc_encrypt(const uint8_t *in, uint8_t *out,const size_t length, const haes_key_t *key, uint8_t *ivec, bool enc);

/** \brief aes ctr加解密（计数器按大端递增，支持任意长度）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const haes_key_t* 加密密钥
 * \param ivec uint8_t* 16字节计数器，必须可读写
 *
 */
void haes_ctr_crypt(const uint8_t *in, uint8_t *out,const size_t length, const haes_key_t *key, uint8_t *ivec);

/** \brief aes ctr加解密（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const haes_key_t* 加密密钥
 * \param ivec uint8_t* 16字节计数器，必须可读写
 * \return int 0表示成功，-1表示参数非法
 *
 */
int haes_ctr_crypt_ex(const uint8_t *in, uint8_t *out,const size_t length, const haes_key_t *key, uint8_t *ivec);

/** \brief aes cfb128加解密（支持任意长度与流式状态）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const haes_key_t* 加密密钥
 * \param ivec uint8_t* 16字节反馈向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 * \param enc bool 是否为加密
 *
 */
void haes_cfb128_encrypt(const uint8_t *in, uint8_t *out,const size_t length, const haes_key_t *key, uint8_t *ivec, size_t *num, bool enc);

/** \brief aes cfb128加解密（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const haes_key_t* 加密密钥
 * \param ivec uint8_t* 16字节反馈向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 * \param enc bool 是否为加密
 * \return int 0表示成功，-1表示参数非法
 *
 */
int haes_cfb128_encrypt_ex(const uint8_t *in, uint8_t *out,const size_t length, const haes_key_t *key, uint8_t *ivec, size_t *num, bool enc);

/** \brief aes ofb加解密（支持任意长度与流式状态）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const haes_key_t* 加密密钥
 * \param ivec uint8_t* 16字节密钥流向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 *
 */
void haes_ofb_encrypt(const uint8_t *in, uint8_t *out,const size_t length, const haes_key_t *key, uint8_t *ivec, size_t *num);

/** \brief aes ofb加解密（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param key const haes_key_t* 加密密钥
 * \param ivec uint8_t* 16字节密钥流向量，必须可读写
 * \param num size_t* 当前块内偏移，首次调用前须为0
 * \return int 0表示成功，-1表示参数非法
 *
 */
int haes_ofb_encrypt_ex(const uint8_t *in, uint8_t *out,const size_t length, const haes_key_t *key, uint8_t *ivec, size_t *num);

typedef struct haes_xts_context haes_xts_context_t;
struct haes_xts_context
{
    haes_key_t key1;                        /**< 数据密钥K1加密密钥 */
    haes_key_t key1_dec;                    /**< 数据密钥K1解密密钥 */
    haes_key_t key2;                        /**< tweak密钥K2加密密钥 */
};

/** \brief AES-XTS初始化密钥（IEEE P1619 / SP 800-38E）
 *
 * userKey按K1||K2排列，长度为2*bits/8字节。bits为数据密钥长度，
 * 128对应AES-128-XTS（K1、K2各16字节），256对应AES-256-XTS（各32字节）。
 *
 * \param ctx haes_xts_context_t* XTS上下文
 * \param userKey const uint8_t* 双密钥数据
 * \param bits int 数据密钥长度，仅支持128/256
 * \return int 0表示成功，-1表示参数非法
 *
 */
int haes_xts_set_key(haes_xts_context_t *ctx,const uint8_t *userKey,const int bits);

/** \brief AES-XTS加密单个数据单元
 *
 * 支持16字节整倍数以及非整倍数（ciphertext stealing）。tweak为128位
 * 数据单元序号（小端字节序），函数不会修改调用者的tweak。
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据，允许与in相同
 * \param length size_t 数据长度，必须不小于16字节
 * \param ctx const haes_xts_context_t* XTS上下文
 * \param tweak const uint8_t* 16字节tweak
 *
 */
void haes_xts_encrypt(const uint8_t *in,uint8_t *out,const size_t length,const haes_xts_context_t *ctx,const uint8_t tweak[HAES_BLOCK_SIZE]);

/** \brief AES-XTS加密单个数据单元（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据，允许与in相同
 * \param length size_t 数据长度，必须不小于16字节
 * \param ctx const haes_xts_context_t* XTS上下文
 * \param tweak const uint8_t* 16字节tweak
 * \return int 0表示成功，-1表示参数非法
 *
 */
int haes_xts_encrypt_ex(const uint8_t *in,uint8_t *out,const size_t length,const haes_xts_context_t *ctx,const uint8_t tweak[HAES_BLOCK_SIZE]);

/** \brief AES-XTS解密单个数据单元
 *
 * 支持16字节整倍数以及非整倍数（ciphertext stealing）。tweak为128位
 * 数据单元序号（小端字节序），函数不会修改调用者的tweak。
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据，允许与in相同
 * \param length size_t 数据长度，必须不小于16字节
 * \param ctx const haes_xts_context_t* XTS上下文
 * \param tweak const uint8_t* 16字节tweak
 *
 */
void haes_xts_decrypt(const uint8_t *in,uint8_t *out,const size_t length,const haes_xts_context_t *ctx,const uint8_t tweak[HAES_BLOCK_SIZE]);

/** \brief AES-XTS解密单个数据单元（参数非法时返回-1）
 *
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据，允许与in相同
 * \param length size_t 数据长度，必须不小于16字节
 * \param ctx const haes_xts_context_t* XTS上下文
 * \param tweak const uint8_t* 16字节tweak
 * \return int 0表示成功，-1表示参数非法
 *
 */
int haes_xts_decrypt_ex(const uint8_t *in,uint8_t *out,const size_t length,const haes_xts_context_t *ctx,const uint8_t tweak[HAES_BLOCK_SIZE]);

typedef struct haes_gcm_context haes_gcm_context_t;
struct haes_gcm_context
{
    haes_key_t key;                         /**< AES加密密钥 */
    uint8_t h[HAES_BLOCK_SIZE];             /**< GHASH子密钥 */
};

/** \brief AES-GCM初始化密钥
 *
 * \param ctx haes_gcm_context_t* GCM上下文
 * \param userKey const uint8_t* 密钥
 * \param bits int 128/192/256
 * \return int 0表示成功
 */
int haes_gcm_set_key(haes_gcm_context_t *ctx,const uint8_t *userKey,const int bits);

/** \brief AES-GCM加密
 *
 * \param ctx const haes_gcm_context_t* GCM上下文
 * \param iv const uint8_t* IV
 * \param iv_length size_t IV长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文
 * \param tag uint8_t[16] 认证标签
 * \return bool 是否成功
 */
bool haes_gcm_encrypt(const haes_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAES_BLOCK_SIZE]);

/** \brief AES-GCM解密
 *
 * \param ctx const haes_gcm_context_t* GCM上下文
 * \param iv const uint8_t* IV
 * \param iv_length size_t IV长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t[16] 认证标签
 * \param out uint8_t* 明文
 * \return bool 是否成功且标签校验通过
 */
bool haes_gcm_decrypt(const haes_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HAES_BLOCK_SIZE],uint8_t *out);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HAES_H__
