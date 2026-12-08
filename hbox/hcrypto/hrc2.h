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
#ifdef __cplusplus
}
#endif
#endif
