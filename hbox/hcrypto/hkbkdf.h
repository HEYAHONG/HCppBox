/***************************************************************
 * Name:      hkbkdf.h
 * Purpose:   声明KBKDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HKBKDF_H__
#define __HKBKDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HKBKDF_MAX_OUTPUT_LENGTH
#define HKBKDF_MAX_OUTPUT_LENGTH (1024u*1024u)
#endif

/** \brief KBKDF迭代模式(SP 800-108)
 */
typedef enum hkbkdf_mode
{
    HKBKDF_MODE_COUNTER             =   1,  /**< Counter Mode */
    HKBKDF_MODE_FEEDBACK            =   2,  /**< Feedback Mode */
    HKBKDF_MODE_DOUBLE_PIPELINE     =   3   /**< Double-Pipeline Mode */
} hkbkdf_mode_t;

/** \brief KBKDF计算(SP 800-108,HMAC PRF)
 *
 * Fixed Input Data按Label[||0x00][||Context][||L]拼接,0x00由include_separator控制,
 * L为输出比特数,由include_l控制。Feedback Mode的IV作为K(0),长度必须为0或摘要长度。
 * Double-Pipeline Mode的A(0)为Fixed Input Data,A(i)=PRF(KI,A(i-1)),K(i)使用A(i)。
 *
 * \param hash hhkdf_hash_t HMAC使用的摘要
 * \param mode hkbkdf_mode_t 迭代模式
 * \param key const uint8_t* 密钥KI
 * \param key_length size_t 密钥长度
 * \param label const uint8_t* Label
 * \param label_length size_t Label长度
 * \param context const uint8_t* Context
 * \param context_length size_t Context长度
 * \param iv const uint8_t* Feedback Mode的IV
 * \param iv_length size_t IV长度,必须为0或摘要长度
 * \param r_bits uint32_t 计数器比特数,仅支持8/16/24/32
 * \param include_l bool 是否包含L
 * \param include_separator bool 是否包含Label与Context之间的0x00
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hkbkdf(hhkdf_hash_t hash,hkbkdf_mode_t mode,const uint8_t *key,size_t key_length,const uint8_t *label,size_t label_length,const uint8_t *context,size_t context_length,const uint8_t *iv,size_t iv_length,uint32_t r_bits,bool include_l,bool include_separator,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HKBKDF_H__
