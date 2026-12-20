/***************************************************************
 * Name:      hscrypt.h
 * Purpose:   声明scrypt接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSCRYPT_H__
#define __HSCRYPT_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HSPSCRYPT_MAX_N
#define HSPSCRYPT_MAX_N (1u<<20)
#endif

#ifndef HSPSCRYPT_MAX_MEMORY
#define HSPSCRYPT_MAX_MEMORY (1024u*1024u*1024u)
#endif

#ifndef HSPSCRYPT_MAX_OUTPUT_LENGTH
#define HSPSCRYPT_MAX_OUTPUT_LENGTH 1024u
#endif

/** \brief scrypt密钥派生(RFC 7914)
 *
 * scrypt(password,salt,N,r,p,dKLen)=PBKDF2-HMAC-SHA256(password,
 *   scryptROMix^p(PBKDF2-HMAC-SHA256(password,salt,1,128*r*p)),1,dKLen)。
 *
 * N必须为大于1的2的幂,r与p必须大于0,且内存用量128*r*(N+p+2)不得超过
 * HSPSCRYPT_MAX_MEMORY。
 *
 * \param password const uint8_t* 口令,password_length为0时可为NULL
 * \param password_length size_t 口令长度
 * \param salt const uint8_t* 盐,salt_length为0时可为NULL
 * \param salt_length size_t 盐长度
 * \param N uint64_t CPU/内存代价,范围2~HSPSCRYPT_MAX_N且为2的幂
 * \param r uint32_t 块大小,必须大于0
 * \param p uint32_t 并行度,必须大于0
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,范围1~HSPSCRYPT_MAX_OUTPUT_LENGTH
 * \return int 0=成功,-1=参数错误或内存不足
 */
int hscrypt(const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint64_t N,uint32_t r,uint32_t p,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSCRYPT_H__
