/***************************************************************
 * Name:      hrc4_hmac_md5.h
 * Purpose:   声明hrc4_hmac_md5接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HRC4_HMAC_MD5_H__
#define __HRC4_HMAC_MD5_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hrc4.h"
#include "hhmac.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * RC4-HMAC-MD5拼接模式（兼容OpenSSL RC4-HMAC-MD5）。
 *  - 未设置TLS AAD时：仅执行RC4流加密，输出长度与输入相同。
 *  - 设置TLS AAD时：AAD末尾2字节为大端长度，加密时表示明文长度，
 *    解密时表示密文长度（含16字节HMAC）。加密输出为密文||HMAC-MD5。
 *  - HMAC-MD5覆盖TLS AAD与明文。
 */

#define HRC4_HMAC_MD5_DIGEST_SIZE       16
#define HRC4_HMAC_MD5_TLS_AAD_SIZE      13
#define HRC4_HMAC_MD5_KEY_SIZE          16
#define HRC4_HMAC_MD5_MAC_KEY_SIZE      16

typedef struct
{
    hrc4_context_t      rc4;
    hhmac_md5_context_t hmac;
    uint8_t             aad[HRC4_HMAC_MD5_TLS_AAD_SIZE];
    bool                tls;
    bool                initialized;
}   hrc4_hmac_md5_context_t;

/** \brief 设置RC4密钥与HMAC密钥
 *
 * \param ctx hrc4_hmac_md5_context_t* 上下文
 * \param key const uint8_t* RC4密钥
 * \param key_length size_t RC4密钥长度，必须大于0
 * \param mac_key const uint8_t* HMAC密钥，可为NULL（此时mac_key_length须为0）
 * \param mac_key_length size_t HMAC密钥长度
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hrc4_hmac_md5_set_key(hrc4_hmac_md5_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *mac_key,size_t mac_key_length);

/** \brief 设置TLS AAD（启用TLS拼接模式）
 *
 * \param ctx hrc4_hmac_md5_context_t* 上下文
 * \param aad const uint8_t[HRC4_HMAC_MD5_TLS_AAD_SIZE] 13字节TLS AAD
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hrc4_hmac_md5_set_tls_aad(hrc4_hmac_md5_context_t *ctx,const uint8_t aad[HRC4_HMAC_MD5_TLS_AAD_SIZE]);

/** \brief RC4-HMAC-MD5加密
 *
 * \param ctx const hrc4_hmac_md5_context_t* 上下文
 * \param in const uint8_t* 明文
 * \param in_length size_t 明文长度
 * \param out uint8_t* 密文（TLS模式下为密文||HMAC）
 * \param out_size size_t 输出缓冲区长度
 * \param out_length size_t* 输出实际长度
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hrc4_hmac_md5_encrypt(const hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length);

/** \brief RC4-HMAC-MD5解密并校验
 *
 * \param ctx const hrc4_hmac_md5_context_t* 上下文
 * \param in const uint8_t* 密文（TLS模式下为密文||HMAC）
 * \param in_length size_t 密文长度
 * \param out uint8_t* 明文
 * \param out_size size_t 输出缓冲区长度，TLS模式下至少为输入长度减16
 * \param out_length size_t* 输出实际长度
 * \return int 0表示成功，-1表示参数非法或HMAC校验失败
 *
 */
int hrc4_hmac_md5_decrypt(const hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length);

#ifdef __cplusplus
}
#endif
#endif
