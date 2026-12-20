/* ARIA block cipher (RFC 5794). Core adapted from LibTomCrypt (Unlicense). */
#ifndef __HARIA_H__
#define __HARIA_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { unsigned char ek[17*16]; unsigned char dk[17*16]; int R; } haria_context_t;
bool haria_set_key(haria_context_t *ctx,const uint8_t *key,size_t key_length);
bool haria_encrypt_block(const haria_context_t *ctx,const uint8_t in[16],uint8_t out[16]);
bool haria_decrypt_block(const haria_context_t *ctx,const uint8_t in[16],uint8_t out[16]);
/* CTR: 128-bit big-endian counter. */
void haria_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const haria_context_t *ctx,uint8_t *ivec);
int haria_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const haria_context_t *ctx,uint8_t *ivec);
/* CFB128/OFB: *num is the block offset (0..15) and must be 0 on first use. */
void haria_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const haria_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
int haria_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const haria_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
void haria_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const haria_context_t *ctx,uint8_t *ivec,size_t *num);
int haria_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const haria_context_t *ctx,uint8_t *ivec,size_t *num);
/* iv仅作为输入使用，函数不会回写iv。length必须是16的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void haria_cbc_encrypt(const haria_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与haria_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int haria_cbc_encrypt_ex(const haria_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

typedef struct haria_gcm_context haria_gcm_context_t;
struct haria_gcm_context
{
    haria_context_t key;                    /**< ARIA加密密钥 */
    uint8_t h[16];                          /**< GHASH子密钥 */
    bool key_set;                           /**< 是否已成功设置密钥 */
};

/** \brief ARIA-GCM初始化密钥
 *
 * \param ctx haria_gcm_context_t* GCM上下文
 * \param userKey const uint8_t* 密钥
 * \param key_length size_t 密钥长度（16/24/32）
 * \return int 0表示成功
 *
 */
int haria_gcm_set_key(haria_gcm_context_t *ctx,const uint8_t *userKey,const size_t key_length);

/** \brief ARIA-GCM加密
 *
 * \param ctx const haria_gcm_context_t* GCM上下文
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
bool haria_gcm_encrypt(const haria_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[16]);

/** \brief ARIA-GCM解密
 *
 * \param ctx const haria_gcm_context_t* GCM上下文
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
bool haria_gcm_decrypt(const haria_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[16],uint8_t *out);

typedef struct haria_ccm_context haria_ccm_context_t;
struct haria_ccm_context
{
    haria_context_t key;                    /**< ARIA加密密钥 */
    size_t tag_length;                      /**< 标签长度 */
    bool key_set;                           /**< 是否已成功设置密钥 */
};

/** \brief ARIA-CCM初始化密钥
 *
 * \param ctx haria_ccm_context_t* CCM上下文
 * \param userKey const uint8_t* 密钥
 * \param key_length size_t 密钥长度（16/24/32）
 * \param tag_length size_t 标签长度（4~16，偶数）
 * \return int 0表示成功
 *
 */
int haria_ccm_set_key(haria_ccm_context_t *ctx,const uint8_t *userKey,const size_t key_length,const size_t tag_length);

/** \brief ARIA-CCM加密
 *
 * \param ctx const haria_ccm_context_t* CCM上下文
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
bool haria_ccm_encrypt(const haria_ccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag);

/** \brief ARIA-CCM解密
 *
 * \param ctx const haria_ccm_context_t* CCM上下文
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
bool haria_ccm_decrypt(const haria_ccm_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out);
#ifdef __cplusplus
}
#endif
#endif
