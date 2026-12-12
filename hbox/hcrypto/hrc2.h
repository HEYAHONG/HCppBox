/* RC2 block cipher (RFC 2268). Core adapted from LibTomCrypt (Unlicense). */
#ifndef __HRC2_H__
#define __HRC2_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { unsigned xkey[64]; } hrc2_context_t;
bool hrc2_set_key(hrc2_context_t *ctx,const uint8_t *key,size_t key_length,size_t effective_bits);
bool hrc2_encrypt_block(const hrc2_context_t *ctx,const uint8_t in[8],uint8_t out[8]);
bool hrc2_decrypt_block(const hrc2_context_t *ctx,const uint8_t in[8],uint8_t out[8]);
/* CTR: 64-bit big-endian counter (RC2 block size is 64 bits). */
void hrc2_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec);
int hrc2_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec);
/* CFB128/OFB: *num is the block offset (0..7) and must be 0 on first use. */
void hrc2_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
int hrc2_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
void hrc2_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num);
int hrc2_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num);
#ifdef __cplusplus
}
#endif
#endif
