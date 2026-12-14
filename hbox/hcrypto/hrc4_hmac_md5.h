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
 *  - hrc4_hmac_md5_encrypt/decrypt为一次性接口，不推进上下文RC4状态(仅单次使用)。
 *  - hrc4_hmac_md5_encrypt_update/decrypt_update在成功后推进上下文RC4状态，
 *    用于连续处理同一密钥下的多条记录/多段数据；非TLS模式下连续两次update
 *    等价于对拼接数据的一次加密。
 *  - decrypt_update在MAC校验失败时不推进RC4状态。由于对端已消耗了该记录的
 *    密钥流，本地上下文与对端失步；调用方必须终止连接，不得继续使用该上下文
 *    处理后续记录。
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

/** \brief RC4-HMAC-MD5加密(一次性接口,不推进上下文状态)
 *
 * 本接口从上下文当前RC4状态开始加密，但不更新上下文中的RC4状态，
 * 仅适用于单次使用。多记录/多片段场景请使用hrc4_hmac_md5_encrypt_update。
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

/** \brief RC4-HMAC-MD5解密并校验(一次性接口,不推进上下文状态)
 *
 * 本接口从上下文当前RC4状态开始解密，但不更新上下文中的RC4状态，
 * 仅适用于单次使用。多记录/多片段场景请使用hrc4_hmac_md5_decrypt_update。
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

/** \brief RC4-HMAC-MD5加密并推进上下文RC4状态
 *
 * 与hrc4_hmac_md5_encrypt输出一致，但成功后上下文RC4状态向前推进out_length字节。
 * 连续两次调用等价于对两段明文拼接后调用一次hrc4_hmac_md5_encrypt(非TLS模式)。
 * 失败时不推进状态。
 *
 * \param ctx hrc4_hmac_md5_context_t* 上下文
 * \param in const uint8_t* 明文
 * \param in_length size_t 明文长度
 * \param out uint8_t* 密文（TLS模式下为密文||HMAC）
 * \param out_size size_t 输出缓冲区长度
 * \param out_length size_t* 输出实际长度
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hrc4_hmac_md5_encrypt_update(hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length);

/** \brief RC4-HMAC-MD5解密并校验,成功后推进上下文RC4状态
 *
 * 与hrc4_hmac_md5_decrypt输出一致，但仅在HMAC校验成功后推进上下文RC4状态。
 * 失败时不推进状态，输出区按一次性接口语义清零。MAC失败后RC4状态不推进，
 * 继续使用该上下文会与对端失步；调用方必须终止连接。
 *
 * \param ctx hrc4_hmac_md5_context_t* 上下文
 * \param in const uint8_t* 密文（TLS模式下为密文||HMAC）
 * \param in_length size_t 密文长度
 * \param out uint8_t* 明文
 * \param out_size size_t 输出缓冲区长度，TLS模式下至少为输入长度减16
 * \param out_length size_t* 输出实际长度
 * \return int 0表示成功，-1表示参数非法或HMAC校验失败
 *
 */
int hrc4_hmac_md5_decrypt_update(hrc4_hmac_md5_context_t *ctx,const uint8_t *in,size_t in_length,uint8_t *out,size_t out_size,size_t *out_length);

/** \brief 显式推进上下文RC4状态
 *
 * 丢弃length字节的RC4密钥流，用于与对端保持状态同步。
 *
 * \param ctx hrc4_hmac_md5_context_t* 上下文
 * \param length size_t 推进的字节数
 * \return int 0表示成功，-1表示参数非法
 *
 */
int hrc4_hmac_md5_advance(hrc4_hmac_md5_context_t *ctx,size_t length);

#ifdef __cplusplus
}
#endif
#endif
