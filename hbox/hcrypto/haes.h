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
#include "../hdefaults.h"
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

/*
 * AES-NI硬件加速编译期开关(可外部通过-D覆盖)。
 *
 * HAES_AESNI默认1。仅在x86/x86-64且编译器支持AES-NI intrinsics时编译硬件路径,
 * 并在密钥初始化及块运算时通过CPUID(含SSSE3与OS状态检查)运行时检测;
 * 不支持AES-NI、非x86平台或此宏置0时自动使用原有纯软件路径。
 * 启用硬件路径不需要全局-maes选项,不影响公共API与密钥结构ABI。
 */
#ifndef HAES_AESNI
#define HAES_AESNI 1
#endif // HAES_AESNI

#ifndef HCRYPTO_ENABLE_INTERNAL_TEST_API
#define HCRYPTO_ENABLE_INTERNAL_TEST_API 0
#endif // HCRYPTO_ENABLE_INTERNAL_TEST_API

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
 * \note in与out可以相同（支持原地加解密）。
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
    bool key_set;                           /**< 是否已成功设置密钥 */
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
    int bits;                               /**< 有效密钥长度，0表示未设置密钥 */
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

#define HAES_OCB_TAG_SIZE_MAX 16
#define HAES_OCB_NONCE_SIZE_MAX 15

typedef struct haes_ocb_context haes_ocb_context_t;
struct haes_ocb_context
{
    haes_key_t key;                         /**< AES加密密钥 */
    haes_key_t dec_key;                     /**< AES解密密钥 */
    uint8_t l_star[HAES_BLOCK_SIZE];        /**< L_* */
    uint8_t l_dollar[HAES_BLOCK_SIZE];      /**< L_$ */
    uint8_t l_zero[HAES_BLOCK_SIZE];        /**< L_0 */
    int bits;                               /**< 有效密钥长度，0表示未设置密钥 */
};

/** \brief AES-OCB初始化密钥（RFC 7253）
 *
 * \param ctx haes_ocb_context_t* OCB上下文
 * \param userKey const uint8_t* 密钥
 * \param bits int 128/192/256
 * \return int 0表示成功
 *
 */
int haes_ocb_set_key(haes_ocb_context_t *ctx,const uint8_t *userKey,const int bits);

/** \brief AES-OCB加密
 *
 * nonce长度为1~15字节，标签长度1~16字节。明文长度可为任意值。
 *
 * \param ctx const haes_ocb_context_t* OCB上下文
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文
 * \param tag uint8_t* 认证标签
 * \param tag_length size_t 认证标签长度
 * \return bool 是否成功
 *
 */
bool haes_ocb_encrypt(const haes_ocb_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag,size_t tag_length);

/** \brief AES-OCB解密
 *
 * \param ctx const haes_ocb_context_t* OCB上下文
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t* 认证标签
 * \param tag_length size_t 认证标签长度
 * \param out uint8_t* 明文
 * \return bool 标签校验是否通过
 *
 */
bool haes_ocb_decrypt(const haes_ocb_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,size_t tag_length,uint8_t *out);

#define HAES_SIV_TAG_SIZE 16

typedef struct haes_siv_aad haes_siv_aad_t;
struct haes_siv_aad
{
    const uint8_t *data;                    /**< 附加认证数据 */
    size_t length;                          /**< 附加认证数据长度 */
};

typedef struct haes_siv_context haes_siv_context_t;
struct haes_siv_context
{
    haes_key_t mac_key;                     /**< CMAC密钥K1 */
    haes_key_t ctr_key;                     /**< CTR密钥K2 */
    int bits;                               /**< 底层AES密钥长度 */
};

/** \brief AES-SIV初始化密钥（RFC 5297）
 *
 * userKey按K1||K2排列，长度为2*bits/8字节。bits为底层AES密钥长度，
 * 128/192/256分别对应AES-SIV-CMAC-256/384/512。
 *
 * \param ctx haes_siv_context_t* SIV上下文
 * \param userKey const uint8_t* 双密钥数据
 * \param bits int 128/192/256
 * \return int 0表示成功
 *
 */
int haes_siv_set_key(haes_siv_context_t *ctx,const uint8_t *userKey,const int bits);

/** \brief AES-SIV加密
 *
 * 支持多个附加认证数据（最多125个AAD组件，加上明文共126个组件，RFC 5297 §7），SIV（标签）同时作为CTR随机数。
 *
 * \param ctx const haes_siv_context_t* SIV上下文
 * \param aad const haes_siv_aad_t* 附加认证数据数组
 * \param aad_count size_t 附加认证数据个数
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文
 * \param tag uint8_t[16] 认证标签
 * \return bool 是否成功
 *
 */
bool haes_siv_encrypt(const haes_siv_context_t *ctx,const haes_siv_aad_t *aad,size_t aad_count,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAES_SIV_TAG_SIZE]);

/** \brief AES-SIV解密
 *
 * \param ctx const haes_siv_context_t* SIV上下文
 * \param aad const haes_siv_aad_t* 附加认证数据数组
 * \param aad_count size_t 附加认证数据个数
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t[16] 认证标签
 * \param out uint8_t* 明文
 * \return bool 标签校验是否通过
 *
 */
bool haes_siv_decrypt(const haes_siv_context_t *ctx,const haes_siv_aad_t *aad,size_t aad_count,const uint8_t *in,size_t length,const uint8_t tag[HAES_SIV_TAG_SIZE],uint8_t *out);

#define HAES_GCM_SIV_NONCE_SIZE 12
#define HAES_GCM_SIV_TAG_SIZE 16

typedef struct haes_gcm_siv_context haes_gcm_siv_context_t;
struct haes_gcm_siv_context
{
    haes_key_t key;                         /**< AES密钥 */
    int bits;                               /**< 密钥长度 */
};

/** \brief AES-GCM-SIV初始化密钥（RFC 8452）
 *
 * \param ctx haes_gcm_siv_context_t* GCM-SIV上下文
 * \param userKey const uint8_t* 密钥
 * \param bits int 128/192/256
 * \return int 0表示成功
 *
 */
int haes_gcm_siv_set_key(haes_gcm_siv_context_t *ctx,const uint8_t *userKey,const int bits);

/** \brief AES-GCM-SIV加密
 *
 * nonce必须为12字节，标签固定16字节。
 *
 * \param ctx const haes_gcm_siv_context_t* GCM-SIV上下文
 * \param nonce const uint8_t[12] 随机数
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文
 * \param tag uint8_t[16] 认证标签
 * \return bool 是否成功
 *
 */
bool haes_gcm_siv_encrypt(const haes_gcm_siv_context_t *ctx,const uint8_t nonce[HAES_GCM_SIV_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAES_GCM_SIV_TAG_SIZE]);

/** \brief AES-GCM-SIV解密
 *
 * \param ctx const haes_gcm_siv_context_t* GCM-SIV上下文
 * \param nonce const uint8_t[12] 随机数
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t[16] 认证标签
 * \param out uint8_t* 明文
 * \return bool 标签校验是否通过
 *
 */
bool haes_gcm_siv_decrypt(const haes_gcm_siv_context_t *ctx,const uint8_t nonce[HAES_GCM_SIV_NONCE_SIZE],const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HAES_GCM_SIV_TAG_SIZE],uint8_t *out);

#define HAES_EAX_TAG_SIZE 16

typedef struct haes_eax_context haes_eax_context_t;
struct haes_eax_context
{
    haes_key_t key;                         /**< AES密钥 */
    int bits;                               /**< 密钥长度 */
};

/** \brief AES-EAX初始化密钥
 *
 * \param ctx haes_eax_context_t* EAX上下文
 * \param userKey const uint8_t* 密钥
 * \param bits int 128/192/256
 * \return int 0表示成功
 *
 */
int haes_eax_set_key(haes_eax_context_t *ctx,const uint8_t *userKey,const int bits);

/** \brief AES-EAX加密
 *
 * 认证标签固定为16字节，nonce与AAD可为任意长度（长度为0时指针可为NULL）。
 *
 * \param ctx const haes_eax_context_t* EAX上下文
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 密文，允许与in相同
 * \param tag uint8_t[16] 认证标签
 * \return bool 是否成功
 *
 */
bool haes_eax_encrypt(const haes_eax_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAES_EAX_TAG_SIZE]);

/** \brief AES-EAX解密
 *
 * \param ctx const haes_eax_context_t* EAX上下文
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t[16] 认证标签
 * \param out uint8_t* 明文，标签校验失败时清零
 * \return bool 标签校验是否通过
 *
 */
bool haes_eax_decrypt(const haes_eax_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HAES_EAX_TAG_SIZE],uint8_t *out);

/** \brief AES密钥包装（RFC 3394）
 *
 * 输入长度必须是8的整数倍且不小于16字节，输出长度为in_length+8。
 *
 * \param kek const uint8_t* 密钥加密密钥
 * \param bits int 128/192/256
 * \param in const uint8_t* 待包装密钥
 * \param in_length size_t 待包装密钥长度
 * \param out uint8_t* 输出缓冲区（至少in_length+8字节）
 * \param out_length size_t* 输出长度
 * \return int 0表示成功
 *
 */
int haes_wrap_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length);

/** \brief AES密钥解包（RFC 3394）
 *
 * 输入长度必须是8的整数倍且不小于24字节，输出长度为in_length-8。
 *
 * \param kek const uint8_t* 密钥加密密钥
 * \param bits int 128/192/256
 * \param in const uint8_t* 已包装密钥
 * \param in_length size_t 已包装密钥长度
 * \param out uint8_t* 输出缓冲区（至少in_length-8字节）
 * \param out_length size_t* 输出长度
 * \return int 0表示成功且完整性校验通过
 *
 */
int haes_unwrap_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length);

/** \brief AES密钥包装（RFC 5649，带填充）
 *
 * 输入长度必须不小于1字节，输出长度为8+8*ceil(in_length/8)。
 *
 * \param kek const uint8_t* 密钥加密密钥
 * \param bits int 128/192/256
 * \param in const uint8_t* 待包装密钥
 * \param in_length size_t 待包装密钥长度
 * \param out uint8_t* 输出缓冲区（至少8+8*ceil(in_length/8)字节）
 * \param out_length size_t* 输出长度
 * \return int 0表示成功
 *
 */
int haes_wrap_pad_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length);

/** \brief AES密钥解包（RFC 5649，带填充）
 *
 * 输出缓冲区至少为in_length-8字节，实际长度由out_length返回。
 *
 * \param kek const uint8_t* 密钥加密密钥
 * \param bits int 128/192/256
 * \param in const uint8_t* 已包装密钥
 * \param in_length size_t 已包装密钥长度
 * \param out uint8_t* 输出缓冲区
 * \param out_length size_t* 输出长度
 * \return int 0表示成功且完整性校验通过
 *
 */
int haes_unwrap_pad_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length);

typedef enum haes_cts_mode
{
    HAES_CTS_CS1=1,                         /**< NIST CS1 */
    HAES_CTS_CS2=2,                         /**< NIST CS2 */
    HAES_CTS_CS3=3                          /**< NIST CS3 */
} haes_cts_mode_t;

/** \brief AES-CBC-CTS加密（密文窃取）
 *
 * 支持任意长度（不小于16字节），CS1/CS2/CS3三种密文窃取模式。
 *
 * \param in const uint8_t* 明文
 * \param out uint8_t* 密文
 * \param length size_t 明文长度
 * \param key const haes_key_t* 加密密钥
 * \param iv const uint8_t[16] 初始向量
 * \param mode haes_cts_mode_t 密文窃取模式
 * \return int 0表示成功
 *
 */
int haes_cbc_cts_encrypt(const uint8_t *in,uint8_t *out,const size_t length,const haes_key_t *key,const uint8_t iv[HAES_BLOCK_SIZE],haes_cts_mode_t mode);

/** \brief AES-CBC-CTS解密（密文窃取）
 *
 * \param in const uint8_t* 密文
 * \param out uint8_t* 明文
 * \param length size_t 密文长度
 * \param key const haes_key_t* 解密密钥
 * \param iv const uint8_t[16] 初始向量
 * \param mode haes_cts_mode_t 密文窃取模式
 * \return int 0表示成功
 *
 */
int haes_cbc_cts_decrypt(const uint8_t *in,uint8_t *out,const size_t length,const haes_key_t *key,const uint8_t iv[HAES_BLOCK_SIZE],haes_cts_mode_t mode);

#define HAES_CBC_HMAC_MAX_MAC_KEY_SIZE 64
#define HAES_CBC_HMAC_SHA1_SIZE 20
#define HAES_CBC_HMAC_SHA256_SIZE 32
#define HAES_CBC_HMAC_SHA512_SIZE 64
#define HAES_CBC_HMAC_TLS_HEADER_SIZE 5

typedef enum haes_cbc_hmac_hash
{
    HAES_CBC_HMAC_SHA1=1,                   /**< HMAC-SHA1 */
    HAES_CBC_HMAC_SHA256=2,                 /**< HMAC-SHA256 */
    HAES_CBC_HMAC_SHA512=3                  /**< HMAC-SHA512 */
} haes_cbc_hmac_hash_t;

typedef struct haes_cbc_hmac_context haes_cbc_hmac_context_t;
struct haes_cbc_hmac_context
{
    haes_key_t enc_key;                     /**< AES加密密钥 */
    haes_key_t dec_key;                     /**< AES解密密钥 */
    uint8_t mac_key[HAES_CBC_HMAC_MAX_MAC_KEY_SIZE]; /**< MAC密钥 */
    size_t mac_key_length;                  /**< MAC密钥长度 */
    size_t mac_size;                        /**< MAC长度 */
    int bits;                               /**< AES密钥长度 */
    haes_cbc_hmac_hash_t hash;              /**< MAC算法 */
    bool encrypt_then_mac;                  /**< 是否使用EtM模式(恒为true) */
};

/*
 * 本接口仅提供Encrypt-then-MAC(RFC 7366)。
 * MAC-then-Encrypt的MAC计算长度与MAC读取位置依赖填充长度,存在Lucky13类
 * 时序泄漏,因此不再支持;调用方不得再依赖MtE。
 */

/** \brief AES-CBC-HMAC-SHA1初始化密钥
 *
 * \param ctx haes_cbc_hmac_context_t* 上下文
 * \param key const uint8_t* AES密钥
 * \param bits int 128/192/256
 * \param mac_key const uint8_t* MAC密钥
 * \param mac_key_length size_t MAC密钥长度（不超过64字节）
 * \return int 0表示成功
 *
 */
int haes_cbc_hmac_sha1_set_key(haes_cbc_hmac_context_t *ctx,const uint8_t *key,const int bits,const uint8_t *mac_key,const size_t mac_key_length);

/** \brief AES-CBC-HMAC-SHA256初始化密钥
 *
 * \param ctx haes_cbc_hmac_context_t* 上下文
 * \param key const uint8_t* AES密钥
 * \param bits int 128/192/256
 * \param mac_key const uint8_t* MAC密钥
 * \param mac_key_length size_t MAC密钥长度（不超过64字节）
 * \return int 0表示成功
 *
 */
int haes_cbc_hmac_sha256_set_key(haes_cbc_hmac_context_t *ctx,const uint8_t *key,const int bits,const uint8_t *mac_key,const size_t mac_key_length);

/** \brief AES-CBC-HMAC-SHA512初始化密钥
 *
 * MAC密钥与MAC长度均为64字节。
 *
 * \param ctx haes_cbc_hmac_context_t* 上下文
 * \param key const uint8_t* AES密钥
 * \param bits int 128/192/256
 * \param mac_key const uint8_t* MAC密钥
 * \param mac_key_length size_t MAC密钥长度（不超过64字节）
 * \return int 0表示成功
 *
 */
int haes_cbc_hmac_sha512_set_key(haes_cbc_hmac_context_t *ctx,const uint8_t *key,const int bits,const uint8_t *mac_key,const size_t mac_key_length);

/** \brief 设置是否为Encrypt-then-MAC模式
 *
 * 本接口仅支持Encrypt-then-MAC。MAC-then-Encrypt因Lucky13类时序泄漏
 * 已不再提供,请求关闭EtM将失败并保持EtM模式。
 *
 * \param ctx haes_cbc_hmac_context_t* 上下文
 * \param enable bool 是否启用EtM（必须为true）
 * \return int 0表示成功,-1表示参数无效或请求关闭EtM
 *
 */
int haes_cbc_hmac_set_encrypt_then_mac(haes_cbc_hmac_context_t *ctx,const bool enable);

/** \brief AES-CBC-HMAC TLS记录加密
 *
 * 输入为TLS明文片段，输出为显式IV||密文||MAC(Encrypt-then-MAC)。
 * header的长度字段应为密文片段长度(不含显式IV与MAC)。
 * 仅支持EtM,MtE不再提供。
 *
 * \param ctx const haes_cbc_hmac_context_t* 上下文
 * \param iv const uint8_t[16] 显式IV
 * \param seq uint64_t 记录序号
 * \param header const uint8_t[5] TLS记录头
 * \param in const uint8_t* 明文
 * \param length size_t 明文长度
 * \param out uint8_t* 输出缓冲区
 * \param out_length size_t* 输出长度
 * \param out_size size_t 输出缓冲区大小
 * \return bool 是否成功
 *
 */
bool haes_cbc_hmac_encrypt(const haes_cbc_hmac_context_t *ctx,const uint8_t iv[HAES_BLOCK_SIZE],const uint64_t seq,const uint8_t header[HAES_CBC_HMAC_TLS_HEADER_SIZE],const uint8_t *in,const size_t length,uint8_t *out,size_t *out_length,const size_t out_size);

/** \brief AES-CBC-HMAC TLS记录解密
 *
 * 输入为显式IV||密文||MAC(Encrypt-then-MAC)，输出为TLS明文片段。
 * 仅支持EtM,MtE记录将直接失败。
 *
 * \param ctx const haes_cbc_hmac_context_t* 上下文
 * \param in const uint8_t* 输入缓冲区
 * \param length size_t 输入长度
 * \param seq uint64_t 记录序号
 * \param header const uint8_t[5] TLS记录头
 * \param out uint8_t* 输出缓冲区
 * \param out_length size_t* 输出长度
 * \param out_size size_t 输出缓冲区大小
 * \return bool 是否成功且MAC/填充校验通过
 *
 */
bool haes_cbc_hmac_decrypt(const haes_cbc_hmac_context_t *ctx,const uint8_t *in,const size_t length,const uint64_t seq,const uint8_t header[HAES_CBC_HMAC_TLS_HEADER_SIZE],uint8_t *out,size_t *out_length,const size_t out_size);

#if HCRYPTO_ENABLE_INTERNAL_TEST_API
/*
 * 内部测试接口(仅单元测试构建启用,默认不进入公共符号表)。
 */
#define HAES_AESNI_TEST_FLAG_CONFIG_ENABLED (1u<<0) /**< 编译期HAES_AESNI非0 */
#define HAES_AESNI_TEST_FLAG_ARCH_X86       (1u<<1) /**< x86/x86-64架构 */
#define HAES_AESNI_TEST_FLAG_CPU_SUPPORTED  (1u<<2) /**< 已编译且运行时CPU/OS支持AES-NI与SSSE3 */
#define HAES_AESNI_TEST_FLAG_HARDWARE_ACTIVE (1u<<3) /**< 当前选择并使用硬件路径 */

typedef enum haes_aesni_test_path
{
    HAES_AESNI_TEST_PATH_AUTO=0,            /**< 按运行时CPU检测自动选择 */
    HAES_AESNI_TEST_PATH_SOFTWARE=1,        /**< 强制纯软件路径 */
    HAES_AESNI_TEST_PATH_HARDWARE=2         /**< 强制硬件路径(仅CPU支持且已编译时可用) */
} haes_aesni_test_path_t;

typedef struct haes_aesni_test_state
{
    uint32_t flags;                         /**< 状态标志 */
    uint32_t path_mode;                     /**< 当前路径选择 */
    uint64_t hw_key_encrypt_count;          /**< 硬件密钥扩展(加密)次数 */
    uint64_t hw_key_decrypt_count;          /**< 硬件密钥扩展(解密)次数 */
    uint64_t hw_encrypt_count;              /**< 硬件块加密次数 */
    uint64_t hw_decrypt_count;              /**< 硬件块解密次数 */
    uint64_t sw_key_encrypt_count;          /**< 软件密钥扩展(加密)次数 */
    uint64_t sw_key_decrypt_count;          /**< 软件密钥扩展(解密)次数 */
    uint64_t sw_encrypt_count;              /**< 软件块加密次数 */
    uint64_t sw_decrypt_count;              /**< 软件块解密次数 */
} haes_aesni_test_state_t;

/** \brief 清零内部路径计数
 *
 */
void haes_aesni_test_reset_counts(void);

/** \brief 查询当前AES-NI配置/运行时状态与路径计数
 *
 * \param state haes_aesni_test_state_t* 状态
 *
 */
void haes_aesni_test_get_state(haes_aesni_test_state_t *state);

/** \brief 选择AES-NI路径
 *
 * \param path haes_aesni_test_path_t 路径
 * \return int 0表示成功,-1表示非法或当前不可用
 *
 */
int haes_aesni_test_set_path(haes_aesni_test_path_t path);
#endif // HCRYPTO_ENABLE_INTERNAL_TEST_API

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HAES_H__
