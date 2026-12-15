/* Serpent block cipher. Core adapted from LibTomCrypt (Unlicense). */
#ifndef __HSERPENT_H__
#define __HSERPENT_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C" {
#endif
#define HSERPENT_BLOCK_SIZE 16
#define HSERPENT_MIN_KEY_SIZE 16
#define HSERPENT_MAX_KEY_SIZE 32
typedef struct { uint32_t k[33*4]; } hserpent_context_t;
bool hserpent_set_key(hserpent_context_t *ctx,const uint8_t *key,size_t key_length);
bool hserpent_encrypt_block(const hserpent_context_t *ctx,const uint8_t in[HSERPENT_BLOCK_SIZE],uint8_t out[HSERPENT_BLOCK_SIZE]);
bool hserpent_decrypt_block(const hserpent_context_t *ctx,const uint8_t in[HSERPENT_BLOCK_SIZE],uint8_t out[HSERPENT_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是16的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hserpent_cbc_encrypt(const hserpent_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hserpent_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hserpent_cbc_encrypt_ex(const hserpent_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* CTR: 128-bit big-endian counter. */
void hserpent_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec);
int hserpent_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec);
/* CFB128/OFB: *num is the block offset (0..15) and must be 0 on first use. */
void hserpent_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
int hserpent_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num,bool enc);
void hserpent_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num);
int hserpent_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num);
#ifdef __cplusplus
}
#endif
#endif
