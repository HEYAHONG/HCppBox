/***************************************************************
 * Name:      hsshkdf.h
 * Purpose:   声明SSH KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSSHKDF_H__
#define __HSSHKDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HSSHKDF_MAX_OUTPUT_LENGTH
#define HSSHKDF_MAX_OUTPUT_LENGTH (1024u*1024u)
#endif

/** \brief SSH KDF派生类型(RFC 4253)
 */
typedef enum hsshkdf_type
{
    HSSHKDF_TYPE_A  =   'A',    /**< 初始IV,客户端到服务器 */
    HSSHKDF_TYPE_B  =   'B',    /**< 初始IV,服务器到客户端 */
    HSSHKDF_TYPE_C  =   'C',    /**< 加密密钥,客户端到服务器 */
    HSSHKDF_TYPE_D  =   'D',    /**< 加密密钥,服务器到客户端 */
    HSSHKDF_TYPE_E  =   'E',    /**< 完整性密钥,客户端到服务器 */
    HSSHKDF_TYPE_F  =   'F'     /**< 完整性密钥,服务器到客户端 */
} hsshkdf_type_t;

/** \brief SSH KDF(RFC 4253 第7.2节)
 *
 * 首块为Hash(K||H||X||session_id),后续块为
 * Hash(K||H||已产生输出),X为类型字符。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param type hsshkdf_type_t 派生类型A~F
 * \param key const uint8_t* 共享秘密K
 * \param key_length size_t K长度,必须大于0
 * \param xcghash const uint8_t* 交换哈希H
 * \param xcghash_length size_t H长度,必须大于0
 * \param session_id const uint8_t* 会话标识
 * \param session_id_length size_t 会话标识长度,必须大于0
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hsshkdf(hhkdf_hash_t hash,hsshkdf_type_t type,const uint8_t *key,size_t key_length,const uint8_t *xcghash,size_t xcghash_length,const uint8_t *session_id,size_t session_id_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSSHKDF_H__
