/* Camellia block cipher (RFC 3713). Core adapted from LibTomCrypt (Unlicense). */
#ifndef __HCAMELLIA_H__
#define __HCAMELLIA_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint64_t kw[4]; uint64_t k[24]; uint64_t kl[6]; int R; } hcamellia_context_t;
bool hcamellia_set_key(hcamellia_context_t *ctx,const uint8_t *key,size_t key_length);
bool hcamellia_encrypt_block(const hcamellia_context_t *ctx,const uint8_t in[16],uint8_t out[16]);
bool hcamellia_decrypt_block(const hcamellia_context_t *ctx,const uint8_t in[16],uint8_t out[16]);
/* iv仅作为输入使用，函数不会回写iv。length必须是16的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hcamellia_cbc_encrypt(const hcamellia_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hcamellia_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hcamellia_cbc_encrypt_ex(const hcamellia_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* CTR: 128-bit big-endian counter. */
void hcamellia_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec);
int hcamellia_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec);
/* CFB128/OFB: *num is the block offset (0..15) and must be 0 on first use. */
void hcamellia_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
int hcamellia_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
void hcamellia_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num);
int hcamellia_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num);

typedef struct hcamellia_gcm_context hcamellia_gcm_context_t;
struct hcamellia_gcm_context
{
    hcamellia_context_t key;                /**< Camellia加密密钥 */
    uint8_t h[16];                          /**< GHASH子密钥 */
    bool key_set;                           /**< 是否已成功设置密钥 */
};

/** \brief Camellia-GCM初始化密钥
 *
 * \param ctx hcamellia_gcm_context_t* GCM上下文
 * \param userKey const uint8_t* 密钥
 * \param key_length size_t 密钥长度（16/24/32）
 * \return int 0表示成功
 *
 */
int hcamellia_gcm_set_key(hcamellia_gcm_context_t *ctx,const uint8_t *userKey,const size_t key_length);

/** \brief Camellia-GCM加密
 *
 * \param ctx const hcamellia_gcm_context_t* GCM上下文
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
bool hcamellia_gcm_encrypt(const hcamellia_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t tag[16]);

/** \brief Camellia-GCM解密
 *
 * \param ctx const hcamellia_gcm_context_t* GCM上下文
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
bool hcamellia_gcm_decrypt(const hcamellia_gcm_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t tag[16],uint8_t *out);
#ifdef __cplusplus
}
#endif
#endif
