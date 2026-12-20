/***************************************************************
 * Name:      hargon2.h
 * Purpose:   声明Argon2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HARGON2_H__
#define __HARGON2_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HARGON2_MIN_SALT_LENGTH
#define HARGON2_MIN_SALT_LENGTH 8u
#endif

#ifndef HARGON2_MAX_INPUT_LENGTH
#define HARGON2_MAX_INPUT_LENGTH 65536u
#endif

#ifndef HARGON2_MAX_MEMORY
#define HARGON2_MAX_MEMORY 1048576u
#endif

#ifndef HARGON2_MAX_ITERATIONS
#define HARGON2_MAX_ITERATIONS 65535u
#endif

#ifndef HARGON2_MAX_PARALLELISM
#define HARGON2_MAX_PARALLELISM 64u
#endif

#ifndef HARGON2_MAX_OUTPUT_LENGTH
#define HARGON2_MAX_OUTPUT_LENGTH 1024u
#endif

/** \brief Argon2类型(RFC 9106)
 */
typedef enum hargon2_type
{
    HARGON2_TYPE_D   =   0,  /**< Argon2d,数据相关寻址 */
    HARGON2_TYPE_I   =   1,  /**< Argon2i,数据无关寻址 */
    HARGON2_TYPE_ID  =   2   /**< Argon2id,混合寻址 */
} hargon2_type_t;

/** \brief Argon2密钥派生(RFC 9106)
 *
 * 版本固定为0x13(1.3),lanes与parallelism含义相同,内部按单线程计算。
 * memory为内存代价(单位KiB),必须满足memory>=8*parallelism。
 *
 * \param type hargon2_type_t 类型
 * \param password const uint8_t* 口令,password_length为0时可为NULL
 * \param password_length size_t 口令长度,最大为HARGON2_MAX_INPUT_LENGTH
 * \param salt const uint8_t* 盐,不能为NULL
 * \param salt_length size_t 盐长度,范围HARGON2_MIN_SALT_LENGTH~HARGON2_MAX_INPUT_LENGTH
 * \param secret const uint8_t* 密钥,secret_length为0时可为NULL
 * \param secret_length size_t 密钥长度,最大为HARGON2_MAX_INPUT_LENGTH
 * \param ad const uint8_t* 关联数据,ad_length为0时可为NULL
 * \param ad_length size_t 关联数据长度,最大为HARGON2_MAX_INPUT_LENGTH
 * \param memory uint32_t 内存代价(KiB),范围8*parallelism~HARGON2_MAX_MEMORY
 * \param iterations uint32_t 迭代次数,范围1~HARGON2_MAX_ITERATIONS
 * \param parallelism uint32_t 并行度(lanes),范围1~HARGON2_MAX_PARALLELISM
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,范围4~HARGON2_MAX_OUTPUT_LENGTH
 * \return int 0=成功,-1=参数错误或内存不足
 */
int hargon2(hargon2_type_t type,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,const uint8_t *secret,size_t secret_length,const uint8_t *ad,size_t ad_length,uint32_t memory,uint32_t iterations,uint32_t parallelism,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HARGON2_H__
