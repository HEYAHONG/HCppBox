/***************************************************************
 * Name:      hsskdf.h
 * Purpose:   声明SSKDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSSKDF_H__
#define __HSSKDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HSSKDF_MAX_OUTPUT_LENGTH
#define HSSKDF_MAX_OUTPUT_LENGTH (1024u*1024u)
#endif

/** \brief SSKDF模式(SP 800-56C)
 */
typedef enum hsskdf_mode
{
    HSSKDF_MODE_HASH    =   1,  /**< H(x) */
    HSSKDF_MODE_HMAC    =   2   /**< HMAC-hash(salt,x) */
} hsskdf_mode_t;

/** \brief Single-Step KDF(SP 800-56C)
 *
 * 每个输出块为Hash/ HMAC(salt,Counter||Z||FixedInfo),Counter为大端32位。
 * HASH模式要求salt为NULL且长度为0,HMAC模式允许salt为NULL且长度为0。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param mode hsskdf_mode_t 模式
 * \param salt const uint8_t* HMAC模式的盐
 * \param salt_length size_t 盐长度
 * \param secret const uint8_t* 共享秘密Z
 * \param secret_length size_t 共享秘密长度
 * \param info const uint8_t* 固定信息FixedInfo
 * \param info_length size_t 固定信息长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hsskdf(hhkdf_hash_t hash,hsskdf_mode_t mode,const uint8_t *salt,size_t salt_length,const uint8_t *secret,size_t secret_length,const uint8_t *info,size_t info_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSSKDF_H__
