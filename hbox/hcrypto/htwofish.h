/* Twofish block cipher. Core adapted from LibTomCrypt (Unlicense). */
#ifndef __HTWOFISH_H__
#define __HTWOFISH_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C" {
#endif
#define HTWOFISH_BLOCK_SIZE 16
#define HTWOFISH_MIN_KEY_SIZE 16
#define HTWOFISH_MAX_KEY_SIZE 32
typedef struct { uint32_t K[40]; uint8_t S[32]; uint8_t start; } htwofish_context_t;
bool htwofish_set_key(htwofish_context_t *ctx,const uint8_t *key,size_t key_length);
bool htwofish_encrypt_block(const htwofish_context_t *ctx,const uint8_t in[HTWOFISH_BLOCK_SIZE],uint8_t out[HTWOFISH_BLOCK_SIZE]);
bool htwofish_decrypt_block(const htwofish_context_t *ctx,const uint8_t in[HTWOFISH_BLOCK_SIZE],uint8_t out[HTWOFISH_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是16的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void htwofish_cbc_encrypt(const htwofish_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与htwofish_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int htwofish_cbc_encrypt_ex(const htwofish_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* CTR: 128-bit big-endian counter. */
void htwofish_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec);
int htwofish_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec);
/* CFB128/OFB: *num is the block offset (0..15) and must be 0 on first use. */
void htwofish_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
int htwofish_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
void htwofish_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num);
int htwofish_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num);
#ifdef __cplusplus
}
#endif
#endif
