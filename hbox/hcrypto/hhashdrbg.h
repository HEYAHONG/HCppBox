/***************************************************************
 * Name:      hhashdrbg.h
 * Purpose:   声明Hash-DRBG接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHASHDRBG_H__
#define __HHASHDRBG_H__
#include "../hdefaults.h"
#include "stdbool.h"
#include "stdint.h"
#include "stddef.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HHASH_DRBG_MAX_SEED_LENGTH
#define HHASH_DRBG_MAX_SEED_LENGTH 111
#endif

#ifndef HHASH_DRBG_MAX_OUTPUT_LENGTH
#define HHASH_DRBG_MAX_OUTPUT_LENGTH (1u*1024u*64u)
#endif

#ifndef HHASH_DRBG_RESEED_INTERVAL
#define HHASH_DRBG_RESEED_INTERVAL (1ull<<48)
#endif

/** \brief Hash-DRBG上下文(SP 800-90A)
 *
 * 上下文中的V、C与reseed_counter均为敏感状态,使用完毕后应调用
 * hhash_drbg_cleanup清零。
 */
typedef struct hhash_drbg_context
{
    bool            initialized;        /**< 是否已实例化 */
    hhkdf_hash_t    hash;               /**< 摘要 */
    size_t          hash_length;        /**< 摘要长度 */
    size_t          seed_length;        /**< seed长度 */
    uint8_t         v[HHASH_DRBG_MAX_SEED_LENGTH];  /**< 值V */
    uint8_t         c[HHASH_DRBG_MAX_SEED_LENGTH];  /**< 值C */
    uint64_t        reseed_counter;     /**< 重播种计数器 */
    uint64_t        reseed_interval;    /**< 重播种间隔 */
} hhash_drbg_context_t;

#define HHASH_DRBG_CONTEXT_INIT {false,HHKDF_HASH_SHA256,0,0,{0},{0},0,0}

/** \brief Hash-DRBG实例化
 *
 * \param ctx hhash_drbg_context_t* 上下文
 * \param hash hhkdf_hash_t 摘要,支持SHA-1/SHA-224/SHA-256/SHA-384/SHA-512
 * \param entropy const uint8_t* 熵输入,不能为NULL
 * \param entropy_length size_t 熵输入长度,必须大于0且不低于安全强度(hash_length/2字节)
 * \param nonce const uint8_t* 随机数,可为NULL
 * \param nonce_length size_t 随机数长度
 * \param personalization const uint8_t* 个性化字符串,可为NULL
 * \param personalization_length size_t 个性化字符串长度
 * \return int 0=成功,-1=参数错误
 */
int hhash_drbg_instantiate(hhash_drbg_context_t *ctx,hhkdf_hash_t hash,const uint8_t *entropy,size_t entropy_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *personalization,size_t personalization_length);

/** \brief Hash-DRBG重播种
 *
 * \param ctx hhash_drbg_context_t* 上下文
 * \param entropy const uint8_t* 熵输入,不能为NULL
 * \param entropy_length size_t 熵输入长度,必须大于0且不低于安全强度(hash_length/2字节)
 * \param additional const uint8_t* 附加输入,可为NULL
 * \param additional_length size_t 附加输入长度
 * \return int 0=成功,-1=参数错误
 */
int hhash_drbg_reseed(hhash_drbg_context_t *ctx,const uint8_t *entropy,size_t entropy_length,const uint8_t *additional,size_t additional_length);

/** \brief Hash-DRBG产生随机数
 *
 * \param ctx hhash_drbg_context_t* 上下文
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,必须大于0且不超过HHASH_DRBG_MAX_OUTPUT_LENGTH
 * \param additional const uint8_t* 附加输入,可为NULL
 * \param additional_length size_t 附加输入长度
 * \return int 0=成功,-1=参数错误,-2=需要重播种
 */
int hhash_drbg_generate(hhash_drbg_context_t *ctx,uint8_t *output,size_t output_length,const uint8_t *additional,size_t additional_length);

/** \brief 设置Hash-DRBG重播种间隔
 *
 * \param ctx hhash_drbg_context_t* 上下文
 * \param interval uint64_t 重播种间隔,范围1~HHASH_DRBG_RESEED_INTERVAL
 * \return int 0=成功,-1=参数错误
 */
int hhash_drbg_set_reseed_interval(hhash_drbg_context_t *ctx,uint64_t interval);

/** \brief Hash-DRBG清除敏感状态
 *
 * \param ctx hhash_drbg_context_t* 上下文
 */
void hhash_drbg_cleanup(hhash_drbg_context_t *ctx);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHASHDRBG_H__
