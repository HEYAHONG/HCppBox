/***************************************************************
 * Name:      hcast5.h
 * Purpose:   声明hcast5接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCAST5_H__
#define __HCAST5_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HCAST5_BLOCK_SIZE 8
#define HCAST5_MIN_KEY_SIZE 5
#define HCAST5_MAX_KEY_SIZE 16

typedef struct
{
    uint32_t data[32];
    bool short_key;
}   hcast5_key_t;

/* key_length支持40~128位(5~16字节)，非法参数返回-1。 */
int hcast5_set_key(const uint8_t *key,size_t key_length,hcast5_key_t *ctx);
void hcast5_encrypt_block(const hcast5_key_t *ctx,const uint8_t in[HCAST5_BLOCK_SIZE],uint8_t out[HCAST5_BLOCK_SIZE]);
void hcast5_decrypt_block(const hcast5_key_t *ctx,const uint8_t in[HCAST5_BLOCK_SIZE],uint8_t out[HCAST5_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是HCAST5_BLOCK_SIZE的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hcast5_cbc_encrypt(const hcast5_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hcast5_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hcast5_cbc_encrypt_ex(const hcast5_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

#ifdef __cplusplus
}
#endif
#endif
