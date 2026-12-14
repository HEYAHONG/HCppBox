/***************************************************************
 * Name:      hdes.h
 * Purpose:   声明hdes接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HDES_H__
#define __HDES_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HDES_BLOCK_SIZE 8
#define HDES_KEY_SIZE 8
#define HDES3_KEY_SIZE 24

typedef struct
{
    uint64_t subkeys[16];
}   hdes_key_t;

typedef struct
{
    hdes_key_t k1;
    hdes_key_t k2;
    hdes_key_t k3;
}   hdes3_key_t;

int hdes_set_key(const uint8_t key[HDES_KEY_SIZE],hdes_key_t *ctx);
void hdes_encrypt_block(const hdes_key_t *ctx,const uint8_t in[HDES_BLOCK_SIZE],uint8_t out[HDES_BLOCK_SIZE]);
void hdes_decrypt_block(const hdes_key_t *ctx,const uint8_t in[HDES_BLOCK_SIZE],uint8_t out[HDES_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是HDES_BLOCK_SIZE的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hdes_cbc_encrypt(const hdes_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hdes_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hdes_cbc_encrypt_ex(const hdes_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

int hdes3_set_key_ede(const uint8_t key[HDES3_KEY_SIZE],hdes3_key_t *ctx);
void hdes3_encrypt_block(const hdes3_key_t *ctx,const uint8_t in[HDES_BLOCK_SIZE],uint8_t out[HDES_BLOCK_SIZE]);
void hdes3_decrypt_block(const hdes3_key_t *ctx,const uint8_t in[HDES_BLOCK_SIZE],uint8_t out[HDES_BLOCK_SIZE]);
/* iv仅作为输入使用，函数不会回写iv。length必须是HDES_BLOCK_SIZE的整数倍，否则不处理任何数据。in与out可以相同（支持原地加解密）。 */
void hdes3_cbc_encrypt(const hdes3_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);
/* 与hdes3_cbc_encrypt相同，但参数非法（含length非块大小整数倍）时返回-1。 */
int hdes3_cbc_encrypt_ex(const hdes3_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc);

#ifdef __cplusplus
}
#endif
#endif
