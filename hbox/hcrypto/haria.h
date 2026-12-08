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
#ifdef __cplusplus
}
#endif
#endif
