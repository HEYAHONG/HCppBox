/***************************************************************
 * Name:      hdesx.h
 * Purpose:   声明hdesx接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HDESX_H__
#define __HDESX_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hdes.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HDESX_BLOCK_SIZE 8
#define HDESX_KEY_SIZE 24

typedef struct
{
    hdes_key_t des;
    uint8_t inw[HDESX_BLOCK_SIZE];
    uint8_t outw[HDESX_BLOCK_SIZE];
}   hdesx_key_t;

/* key按DES密钥||输入白化||输出白化排列，固定24字节，非法参数返回-1。 */
int hdesx_set_key(const uint8_t key[HDESX_KEY_SIZE],hdesx_key_t *ctx);
void hdesx_encrypt_block(const hdesx_key_t *ctx,const uint8_t in[HDESX_BLOCK_SIZE],uint8_t out[HDESX_BLOCK_SIZE]);
void hdesx_decrypt_block(const hdesx_key_t *ctx,const uint8_t in[HDESX_BLOCK_SIZE],uint8_t out[HDESX_BLOCK_SIZE]);
/* DESX-CBC，白化在DES前后进行且链接值取白化后的密文。iv仅作为输入使用。in与out可以相同（支持原地加解密）。 */
void hdesx_cbc_encrypt(const hdesx_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hdesx_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hdesx_cbc_encrypt_ex(const hdesx_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

#ifdef __cplusplus
}
#endif
#endif
