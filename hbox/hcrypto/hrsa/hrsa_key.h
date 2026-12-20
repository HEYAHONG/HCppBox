/***************************************************************
 * Name:      hrsa_key.h
 * Purpose:   声明RSA密钥结构
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HRSA_KEY_H__
#define __HRSA_KEY_H__
#include "../../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HRSA_KEY_MAX_BYTES
#define HRSA_KEY_MAX_BYTES      (512)
#endif

/*
 * RSA密钥。各字段均为大端模式，长度字段为0表示未提供该字段。
 */
typedef struct
{
    uint8_t n[HRSA_KEY_MAX_BYTES];      /**< 模数,大端模式 */
    size_t  n_length;
    uint8_t e[HRSA_KEY_MAX_BYTES];      /**< 公钥指数,大端模式 */
    size_t  e_length;
    uint8_t d[HRSA_KEY_MAX_BYTES];      /**< 私钥指数,大端模式 */
    size_t  d_length;
    uint8_t p[HRSA_KEY_MAX_BYTES];      /**< CRT p,大端模式 */
    size_t  p_length;
    uint8_t q[HRSA_KEY_MAX_BYTES];      /**< CRT q,大端模式 */
    size_t  q_length;
    uint8_t dp[HRSA_KEY_MAX_BYTES];     /**< CRT dp,大端模式 */
    size_t  dp_length;
    uint8_t dq[HRSA_KEY_MAX_BYTES];     /**< CRT dq,大端模式 */
    size_t  dq_length;
    uint8_t qinv[HRSA_KEY_MAX_BYTES];   /**< CRT qinv,大端模式 */
    size_t  qinv_length;
}   hrsa_key_t;

/** \brief 获取密钥模数位数
 *
 * \param key const hrsa_key_t* 密钥
 * \return size_t 密钥模数位数(0表示不支持)
 *
 */
size_t hrsa_key_bits(const hrsa_key_t *key);

/** \brief 检查RSA公钥字段是否有效
 *
 * \param key const hrsa_key_t* 密钥
 * \return bool 是否有效
 *
 */
bool hrsa_key_public_is_ok(const hrsa_key_t *key);

/** \brief 检查RSA私钥字段是否有效
 *
 * \param key const hrsa_key_t* 密钥
 * \return bool 是否有效
 *
 */
bool hrsa_key_private_is_ok(const hrsa_key_t *key);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HRSA_KEY_H__
