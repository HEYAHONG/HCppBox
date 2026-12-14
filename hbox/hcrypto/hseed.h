/***************************************************************
 * Name:      hseed.h
 * Purpose:   声明hseed接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSEED_H__
#define __HSEED_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HSEED_BLOCK_SIZE 16
#define HSEED_KEY_SIZE 16

typedef struct
{
    uint32_t data[32];
}   hseed_key_t;

/* 固定128位(16字节)密钥，非法参数返回-1。 */
int hseed_set_key(const uint8_t key[HSEED_KEY_SIZE],hseed_key_t *ctx);
void hseed_encrypt_block(const hseed_key_t *ctx,const uint8_t in[HSEED_BLOCK_SIZE],uint8_t out[HSEED_BLOCK_SIZE]);
void hseed_decrypt_block(const hseed_key_t *ctx,const uint8_t in[HSEED_BLOCK_SIZE],uint8_t out[HSEED_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是HSEED_BLOCK_SIZE的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hseed_cbc_encrypt(const hseed_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hseed_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hseed_cbc_encrypt_ex(const hseed_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

#ifdef __cplusplus
}
#endif
#endif
