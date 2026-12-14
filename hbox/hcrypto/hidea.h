/***************************************************************
 * Name:      hidea.h
 * Purpose:   声明hidea接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HIDEA_H__
#define __HIDEA_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HIDEA_BLOCK_SIZE 8
#define HIDEA_KEY_SIZE 16

typedef struct
{
    uint16_t enc[52];
    uint16_t dec[52];
}   hidea_key_t;

/* 固定128位(16字节)密钥，非法参数返回-1。 */
int hidea_set_key(const uint8_t key[HIDEA_KEY_SIZE],hidea_key_t *ctx);
void hidea_encrypt_block(const hidea_key_t *ctx,const uint8_t in[HIDEA_BLOCK_SIZE],uint8_t out[HIDEA_BLOCK_SIZE]);
void hidea_decrypt_block(const hidea_key_t *ctx,const uint8_t in[HIDEA_BLOCK_SIZE],uint8_t out[HIDEA_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是HIDEA_BLOCK_SIZE的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hidea_cbc_encrypt(const hidea_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hidea_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hidea_cbc_encrypt_ex(const hidea_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

#ifdef __cplusplus
}
#endif
#endif
