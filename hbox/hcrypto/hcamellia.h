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
/* CTR: 128-bit big-endian counter. */
void hcamellia_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec);
int hcamellia_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec);
/* CFB128/OFB: *num is the block offset (0..15) and must be 0 on first use. */
void hcamellia_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
int hcamellia_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
void hcamellia_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num);
int hcamellia_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hcamellia_context_t *ctx,uint8_t *ivec,size_t *num);
#ifdef __cplusplus
}
#endif
#endif
