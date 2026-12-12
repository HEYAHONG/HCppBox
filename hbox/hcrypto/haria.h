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
#ifdef __cplusplus
}
#endif
#endif
