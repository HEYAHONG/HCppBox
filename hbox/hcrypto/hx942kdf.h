/***************************************************************
 * Name:      hx942kdf.h
 * Purpose:   声明X942KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX942KDF_H__
#define __HX942KDF_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hkdf.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HX942KDF_MAX_OUTPUT_LENGTH
#define HX942KDF_MAX_OUTPUT_LENGTH (1024u*1024u)
#endif

#ifndef HX942KDF_MAX_OTHER_INFO_LENGTH
#define HX942KDF_MAX_OTHER_INFO_LENGTH (1024u*1024u)
#endif

/** \brief X9.42密钥封装算法
 */
typedef enum hx942kdf_key_algorithm
{
    HX942KDF_KEY_ALGORITHM_AES128_WRAP   =   1, /**< id-aes128-wrap */
    HX942KDF_KEY_ALGORITHM_AES192_WRAP   =   2, /**< id-aes192-wrap */
    HX942KDF_KEY_ALGORITHM_AES256_WRAP   =   3, /**< id-aes256-wrap */
    HX942KDF_KEY_ALGORITHM_DES3_WRAP     =   4  /**< id-smime-alg-CMS3DESwrap */
} hx942kdf_key_algorithm_t;

/** \brief ANSI X9.42 KDF
 *
 * 按X9.42构造OtherInfo(KeySpecificInfo + partyUInfo/partyVInfo/suppPubInfo/suppPrivInfo),
 * 每个输出块为Hash(Z||OtherInfo),OtherInfo中的counter为大端32位。
 * include_key_length为true时将密钥封装算法密钥长度写入suppPubInfo(单位为比特),
 * 此时不得同时提供supp_pub_info。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param key_algorithm hx942kdf_key_algorithm_t 密钥封装算法
 * \param secret const uint8_t* 共享秘密Z
 * \param secret_length size_t 共享秘密长度
 * \param partyu_info const uint8_t* partyUInfo
 * \param partyu_info_length size_t partyUInfo长度
 * \param partyv_info const uint8_t* partyVInfo
 * \param partyv_info_length size_t partyVInfo长度
 * \param supp_pub_info const uint8_t* suppPubInfo
 * \param supp_pub_info_length size_t suppPubInfo长度
 * \param supp_priv_info const uint8_t* suppPrivInfo
 * \param supp_priv_info_length size_t suppPrivInfo长度
 * \param include_key_length bool 是否将算法密钥长度写入suppPubInfo
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hx942kdf(hhkdf_hash_t hash,hx942kdf_key_algorithm_t key_algorithm,const uint8_t *secret,size_t secret_length,const uint8_t *partyu_info,size_t partyu_info_length,const uint8_t *partyv_info,size_t partyv_info_length,const uint8_t *supp_pub_info,size_t supp_pub_info_length,const uint8_t *supp_priv_info,size_t supp_priv_info_length,bool include_key_length,uint8_t *output,size_t output_length);

/** \brief ANSI X9.42 KDF(预编码OtherInfo可选字段)
 *
 * other_info为已编码的OtherInfo上下文特定可选字段([0]~[3])的DER内容,
 * 本函数将其置于KeySpecificInfo之后,共同组成完整OtherInfo。
 *
 * \param hash hhkdf_hash_t 摘要
 * \param key_algorithm hx942kdf_key_algorithm_t 密钥封装算法
 * \param secret const uint8_t* 共享秘密Z
 * \param secret_length size_t 共享秘密长度
 * \param other_info const uint8_t* 预编码OtherInfo可选字段
 * \param other_info_length size_t 长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度
 * \return int 0=成功,-1=参数错误
 */
int hx942kdf_otherinfo(hhkdf_hash_t hash,hx942kdf_key_algorithm_t key_algorithm,const uint8_t *secret,size_t secret_length,const uint8_t *other_info,size_t other_info_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX942KDF_H__
