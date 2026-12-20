/***************************************************************
 * Name:      hctrdrbg.h
 * Purpose:   声明CTR-DRBG接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCTRDRBG_H__
#define __HCTRDRBG_H__
#include "../hdefaults.h"
#include "stdbool.h"
#include "stdint.h"
#include "stddef.h"
#include "haes.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HCTR_DRBG_MAX_OUTPUT_LENGTH
#define HCTR_DRBG_MAX_OUTPUT_LENGTH (1u*1024u*64u)
#endif

#ifndef HCTR_DRBG_RESEED_INTERVAL
#define HCTR_DRBG_RESEED_INTERVAL (1ull<<48)
#endif

/** \brief CTR-DRBG上下文(SP 800-90A)
 *
 * 上下文中的Key、V与reseed_counter均为敏感状态,使用完毕后应调用
 * hctr_drbg_cleanup清零。
 */
typedef struct hctr_drbg_context
{
    bool            initialized;        /**< 是否已实例化 */
    bool            use_df;             /**< 是否使用派生函数 */
    int             key_bits;           /**< AES密钥长度(128/192/256) */
    size_t          key_length;         /**< AES密钥字节长度 */
    size_t          seed_length;        /**< seed字节长度 */
    uint8_t         key[32];            /**< 密钥Key */
    uint8_t         v[HAES_BLOCK_SIZE]; /**< 值V */
    uint64_t        reseed_counter;     /**< 重播种计数器 */
    uint64_t        reseed_interval;    /**< 重播种间隔 */
} hctr_drbg_context_t;

#define HCTR_DRBG_CONTEXT_INIT {false,true,128,16,32,{0},{0},0,0}

/** \brief CTR-DRBG实例化
 *
 * \param ctx hctr_drbg_context_t* 上下文
 * \param key_bits int AES密钥长度,支持128/192/256
 * \param use_df bool 是否使用派生函数
 * \param entropy const uint8_t* 熵输入,不能为NULL
 * \param entropy_length size_t 熵输入长度,必须大于0且不低于安全强度(key_bits/8字节)
 * \param nonce const uint8_t* 随机数,可为NULL
 * \param nonce_length size_t 随机数长度
 * \param personalization const uint8_t* 个性化字符串,可为NULL
 * \param personalization_length size_t 个性化字符串长度
 * \return int 0=成功,-1=参数错误
 */
int hctr_drbg_instantiate(hctr_drbg_context_t *ctx,int key_bits,bool use_df,const uint8_t *entropy,size_t entropy_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *personalization,size_t personalization_length);

/** \brief CTR-DRBG重播种
 *
 * \param ctx hctr_drbg_context_t* 上下文
 * \param entropy const uint8_t* 熵输入,不能为NULL
 * \param entropy_length size_t 熵输入长度,必须大于0且不低于安全强度(key_bits/8字节)
 * \param additional const uint8_t* 附加输入,可为NULL
 * \param additional_length size_t 附加输入长度
 * \return int 0=成功,-1=参数错误
 */
int hctr_drbg_reseed(hctr_drbg_context_t *ctx,const uint8_t *entropy,size_t entropy_length,const uint8_t *additional,size_t additional_length);

/** \brief CTR-DRBG产生随机数
 *
 * \param ctx hctr_drbg_context_t* 上下文
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,必须大于0且不超过HCTR_DRBG_MAX_OUTPUT_LENGTH
 * \param additional const uint8_t* 附加输入,可为NULL
 * \param additional_length size_t 附加输入长度
 * \return int 0=成功,-1=参数错误,-2=需要重播种
 */
int hctr_drbg_generate(hctr_drbg_context_t *ctx,uint8_t *output,size_t output_length,const uint8_t *additional,size_t additional_length);

/** \brief 设置CTR-DRBG重播种间隔
 *
 * \param ctx hctr_drbg_context_t* 上下文
 * \param interval uint64_t 重播种间隔,范围1~HCTR_DRBG_RESEED_INTERVAL
 * \return int 0=成功,-1=参数错误
 */
int hctr_drbg_set_reseed_interval(hctr_drbg_context_t *ctx,uint64_t interval);

/** \brief CTR-DRBG清除敏感状态
 *
 * \param ctx hctr_drbg_context_t* 上下文
 */
void hctr_drbg_cleanup(hctr_drbg_context_t *ctx);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HCTRDRBG_H__
