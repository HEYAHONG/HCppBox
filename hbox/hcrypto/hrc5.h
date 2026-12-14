/***************************************************************
 * Name:      hrc5.h
 * Purpose:   声明hrc5接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HRC5_H__
#define __HRC5_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HRC5_BLOCK_SIZE 8
#define HRC5_ROUNDS 12
#define HRC5_MIN_KEY_SIZE 1
#define HRC5_MAX_KEY_SIZE 255

typedef struct
{
    uint32_t s[2*(HRC5_ROUNDS+1)];
}   hrc5_key_t;

/* RC5-32/12，key_length支持1~255字节，非法参数返回-1。 */
int hrc5_set_key(const uint8_t *key,size_t key_length,hrc5_key_t *ctx);
void hrc5_encrypt_block(const hrc5_key_t *ctx,const uint8_t in[HRC5_BLOCK_SIZE],uint8_t out[HRC5_BLOCK_SIZE]);
void hrc5_decrypt_block(const hrc5_key_t *ctx,const uint8_t in[HRC5_BLOCK_SIZE],uint8_t out[HRC5_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是HRC5_BLOCK_SIZE的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hrc5_cbc_encrypt(const hrc5_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hrc5_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hrc5_cbc_encrypt_ex(const hrc5_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

#ifdef __cplusplus
}
#endif
#endif
