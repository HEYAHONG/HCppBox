/***************************************************************
 * Name:      hblowfish.h
 * Purpose:   声明hblowfish接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HBLOWFISH_H__
#define __HBLOWFISH_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HBLOWFISH_BLOCK_SIZE 8
#define HBLOWFISH_MIN_KEY_SIZE 4
#define HBLOWFISH_MAX_KEY_SIZE 56

typedef struct
{
    uint32_t p[18];
    uint32_t s[4][256];
}   hblowfish_key_t;

/* key_length支持32~448位(4~56字节)，非法参数返回-1。 */
int hblowfish_set_key(const uint8_t *key,size_t key_length,hblowfish_key_t *ctx);
void hblowfish_encrypt_block(const hblowfish_key_t *ctx,const uint8_t in[HBLOWFISH_BLOCK_SIZE],uint8_t out[HBLOWFISH_BLOCK_SIZE]);
void hblowfish_decrypt_block(const hblowfish_key_t *ctx,const uint8_t in[HBLOWFISH_BLOCK_SIZE],uint8_t out[HBLOWFISH_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是HBLOWFISH_BLOCK_SIZE的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hblowfish_cbc_encrypt(const hblowfish_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hblowfish_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hblowfish_cbc_encrypt_ex(const hblowfish_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

#ifdef __cplusplus
}
#endif
#endif
