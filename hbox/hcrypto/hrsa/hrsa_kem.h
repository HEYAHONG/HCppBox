/***************************************************************
 * Name:      hrsa_kem.h
 * Purpose:   声明RSA-KEM(RSASVE)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HRSA_KEM_H__
#define __HRSA_KEM_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hrsa_key.h"
#include "hrsa1024.h"
#include "hrsa2048.h"
#include "hrsa3072.h"
#include "hrsa4096.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HRSA_KEM_MAX_KEY_BYTES      (HRSA_KEY_MAX_BYTES)

typedef union
{
    hrsa1024_context_t  rsa1024;
    hrsa2048_context_t  rsa2048;
    hrsa3072_context_t  rsa3072;
    hrsa4096_context_t  rsa4096;
}   hrsa_kem_rsa_context_t;

typedef struct
{
    hrsa_kem_rsa_context_t rsa;
}   hrsa_kem_context_t;

/** \brief RSASVE封装(SP 800-56B Rev 2 7.2.1)
 *
 * 随机生成z满足1<z<n-1,密文为c=z^e mod n(无填充),
 * 共享密钥为z的nlen字节大端表示。
 *
 * \param ctx hrsa_kem_context_t* 上下文
 * \param key const hrsa_key_t* 公钥(需要n与e)
 * \param ciphertext uint8_t* 密文输出,长度为密钥模数字节数
 * \param ciphertext_length size_t* 输入为密文缓冲区容量,输出为密文长度
 * \param shared_secret uint8_t* 共享密钥输出
 * \param shared_secret_length size_t* 输入为共享密钥缓冲区容量,输出为共享密钥长度
 * \return bool 是否成功
 */
bool hrsa_kem_encapsulate(hrsa_kem_context_t *ctx,const hrsa_key_t *key,uint8_t *ciphertext,size_t *ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length);

/** \brief RSASVE封装(指定z)
 *
 * 用于测试与确定性向量,要求z长度为nlen且1<z<n-1。
 *
 * \param ctx hrsa_kem_context_t* 上下文
 * \param key const hrsa_key_t* 公钥(需要n与e)
 * \param z const uint8_t* 随机字节串z,大端表示
 * \param z_length size_t z长度,必须等于密钥模数字节数
 * \param ciphertext uint8_t* 密文输出,长度为密钥模数字节数
 * \param ciphertext_length size_t* 输入为密文缓冲区容量,输出为密文长度
 * \param shared_secret uint8_t* 共享密钥输出
 * \param shared_secret_length size_t* 输入为共享密钥缓冲区容量,输出为共享密钥长度
 * \return bool 是否成功
 */
bool hrsa_kem_encapsulate_with_secret(hrsa_kem_context_t *ctx,const hrsa_key_t *key,const uint8_t *z,size_t z_length,uint8_t *ciphertext,size_t *ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length);

/** \brief RSASVE解封装(SP 800-56B Rev 2 7.2.1)
 *
 * 校验密文长度与范围1<c<n-1后计算z=c^d mod n,
 * 输出z的nlen字节大端表示。
 *
 * \param ctx hrsa_kem_context_t* 上下文
 * \param key const hrsa_key_t* 私钥(需要n与d)
 * \param ciphertext const uint8_t* 密文
 * \param ciphertext_length size_t 密文长度,必须等于密钥模数字节数
 * \param shared_secret uint8_t* 共享密钥输出
 * \param shared_secret_length size_t* 输入为共享密钥缓冲区容量,输出为共享密钥长度
 * \return bool 是否成功
 */
bool hrsa_kem_decapsulate(hrsa_kem_context_t *ctx,const hrsa_key_t *key,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HRSA_KEM_H__
