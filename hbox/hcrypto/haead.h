/***************************************************************
 * Name:      haead.h
 * Purpose:   声明分组密码AEAD/XTS共享核心接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HAEAD_H__
#define __HAEAD_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

/*
 * 本文件提供AES/ARIA/SM4等16字节分组密码共用的AEAD与XTS核心，
 * 仅作为内部实现使用。
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HAEAD_BLOCK_SIZE 16

/** \brief 分组加密回调
 *
 * \param ctx const void* 分组密码上下文
 * \param in const uint8_t[16] 输入分组
 * \param out uint8_t[16] 输出分组
 * \return bool 是否成功
 *
 */
typedef bool (*haead_block_encrypt_t)(const void *ctx,const uint8_t in[HAEAD_BLOCK_SIZE],uint8_t out[HAEAD_BLOCK_SIZE]);

/** \brief 分组加解密回调
 *
 * \param ctx const void* 分组密码上下文
 * \param in const uint8_t[16] 输入分组
 * \param out uint8_t[16] 输出分组
 * \param enc bool 是否为加密
 * \return bool 是否成功
 *
 */
typedef bool (*haead_block_crypt_t)(const void *ctx,const uint8_t in[HAEAD_BLOCK_SIZE],uint8_t out[HAEAD_BLOCK_SIZE],bool enc);

/** \brief GF(2^128)乘法（GCM规范，右移约简）
 *
 * \param x uint8_t[16] 被乘数，同时作为结果输出
 * \param h const uint8_t[16] 乘数
 *
 */
void haead_gf_mul(uint8_t x[HAEAD_BLOCK_SIZE],const uint8_t h[HAEAD_BLOCK_SIZE]);

/** \brief GHASH更新（任意长度，末块零填充）
 *
 * \param y uint8_t[16] GHASH状态
 * \param h const uint8_t[16] GHASH子密钥
 * \param data const uint8_t* 数据
 * \param length size_t 数据长度
 *
 */
void haead_ghash_update(uint8_t y[HAEAD_BLOCK_SIZE],const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *data,size_t length);

/** \brief 写入GCM长度块
 *
 * \param block uint8_t[16] 输出块
 * \param aad_bits uint64_t AAD位数
 * \param text_bits uint64_t 密文/明文位数
 *
 */
void haead_ghash_length_block(uint8_t block[HAEAD_BLOCK_SIZE],uint64_t aad_bits,uint64_t text_bits);

/** \brief POLYVAL初始化
 *
 * 将RFC 8452的认证密钥转换为POLYVAL子密钥。
 *
 * \param h uint8_t[16] 输出子密钥
 * \param auth_key const uint8_t[16] 认证密钥
 *
 */
void haead_polyval_init(uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t auth_key[HAEAD_BLOCK_SIZE]);

/** \brief POLYVAL更新（任意长度，末块零填充）
 *
 * \param y uint8_t[16] POLYVAL状态
 * \param h const uint8_t[16] POLYVAL子密钥
 * \param data const uint8_t* 数据
 * \param length size_t 数据长度
 *
 */
void haead_polyval_update(uint8_t y[HAEAD_BLOCK_SIZE],const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *data,size_t length);

typedef struct haead_cmac_context haead_cmac_context_t;
struct haead_cmac_context
{
    haead_block_encrypt_t encrypt;
    const void *ctx;
    uint8_t k1[HAEAD_BLOCK_SIZE];
    uint8_t k2[HAEAD_BLOCK_SIZE];
    uint8_t state[HAEAD_BLOCK_SIZE];
    uint8_t buffer[HAEAD_BLOCK_SIZE];
    size_t used;
};

/** \brief CMAC初始化
 *
 * \param cmac haead_cmac_context_t* CMAC上下文
 * \param encrypt haead_block_encrypt_t 分组加密回调
 * \param ctx const void* 分组密码上下文
 *
 */
void haead_cmac_init(haead_cmac_context_t *cmac,haead_block_encrypt_t encrypt,const void *ctx);

/** \brief CMAC更新
 *
 * \param cmac haead_cmac_context_t* CMAC上下文
 * \param data const uint8_t* 数据
 * \param length size_t 数据长度
 *
 */
void haead_cmac_update(haead_cmac_context_t *cmac,const uint8_t *data,size_t length);

/** \brief CMAC完成
 *
 * \param cmac haead_cmac_context_t* CMAC上下文
 * \param mac uint8_t[16] 输出MAC
 *
 */
void haead_cmac_final(haead_cmac_context_t *cmac,uint8_t mac[HAEAD_BLOCK_SIZE]);

/** \brief 一次性CMAC
 *
 * \param encrypt haead_block_encrypt_t 分组加密回调
 * \param ctx const void* 分组密码上下文
 * \param data const uint8_t* 数据
 * \param length size_t 数据长度
 * \param mac uint8_t[16] 输出MAC
 *
 */
void haead_cmac(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t *data,size_t length,uint8_t mac[HAEAD_BLOCK_SIZE]);

/** \brief GCM加密
 *
 * \param encrypt haead_block_encrypt_t 分组加密回调
 * \param ctx const void* 分组密码上下文
 * \param h const uint8_t[16] GHASH子密钥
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
bool haead_gcm_encrypt(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[HAEAD_BLOCK_SIZE]);

/** \brief GCM解密
 *
 * \param encrypt haead_block_encrypt_t 分组加密回调
 * \param ctx const void* 分组密码上下文
 * \param h const uint8_t[16] GHASH子密钥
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
bool haead_gcm_decrypt(haead_block_encrypt_t encrypt,const void *ctx,const uint8_t h[HAEAD_BLOCK_SIZE],const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[HAEAD_BLOCK_SIZE],uint8_t *out);

/** \brief CCM加密
 *
 * \param encrypt haead_block_encrypt_t 分组加密回调
 * \param ctx const void* 分组密码上下文
 * \param tag_length size_t 标签长度（4~16，偶数）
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
bool haead_ccm_encrypt(haead_block_encrypt_t encrypt,const void *ctx,size_t tag_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag);

/** \brief CCM解密
 *
 * \param encrypt haead_block_encrypt_t 分组加密回调
 * \param ctx const void* 分组密码上下文
 * \param tag_length size_t 标签长度（4~16，偶数）
 * \param nonce const uint8_t* 随机数
 * \param nonce_length size_t 随机数长度（7~13）
 * \param aad const uint8_t* AAD
 * \param aad_length size_t AAD长度
 * \param in const uint8_t* 密文
 * \param length size_t 密文长度
 * \param tag const uint8_t* 认证标签
 * \param out uint8_t* 明文
 * \return bool 标签校验是否通过
 *
 */
bool haead_ccm_decrypt(haead_block_encrypt_t encrypt,const void *ctx,size_t tag_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out);

/** \brief XTS加密单个数据单元
 *
 * \param crypt haead_block_crypt_t 数据分组加解密回调
 * \param data_ctx const void* 数据密钥上下文
 * \param tweak_encrypt haead_block_encrypt_t tweak分组加密回调
 * \param tweak_ctx const void* tweak密钥上下文
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度（不小于16）
 * \param tweak const uint8_t[16] 16字节tweak
 * \return bool 是否成功
 *
 */
bool haead_xts_encrypt(haead_block_crypt_t crypt,const void *data_ctx,haead_block_encrypt_t tweak_encrypt,const void *tweak_ctx,const uint8_t *in,uint8_t *out,size_t length,const uint8_t tweak[HAEAD_BLOCK_SIZE]);

/** \brief XTS解密单个数据单元
 *
 * \param crypt haead_block_crypt_t 数据分组加解密回调
 * \param data_ctx const void* 数据密钥上下文
 * \param tweak_encrypt haead_block_encrypt_t tweak分组加密回调
 * \param tweak_ctx const void* tweak密钥上下文
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度（不小于16）
 * \param tweak const uint8_t[16] 16字节tweak
 * \return bool 是否成功
 *
 */
bool haead_xts_decrypt(haead_block_crypt_t crypt,const void *data_ctx,haead_block_encrypt_t tweak_encrypt,const void *tweak_ctx,const uint8_t *in,uint8_t *out,size_t length,const uint8_t tweak[HAEAD_BLOCK_SIZE]);

/** \brief GF(2^128)加倍（GCM/CMAC左移约简）
 *
 * \param block uint8_t[16] 输入输出块
 *
 */
void haead_block_double(uint8_t block[HAEAD_BLOCK_SIZE]);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HAEAD_H__
