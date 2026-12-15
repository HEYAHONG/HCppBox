/***************************************************************
 * Name:      humac.h
 * Purpose:   声明humac接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * UMAC实现遵循RFC 4418，默认使用AES-128作为底层分组密码。
 **************************************************************/
#ifndef __HUMAC_H__
#define __HUMAC_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "haes.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HUMAC_KEY_SIZE 16
#define HUMAC_NONCE_MAX_SIZE 16
#define HUMAC_TAG32_SIZE 4
#define HUMAC_TAG64_SIZE 8
#define HUMAC_TAG96_SIZE 12
#define HUMAC_TAG128_SIZE 16

typedef struct humac_context humac_context_t;
struct humac_context
{
    haes_key_t pdf_key;                             /**< PDF加密密钥(KDF index=0) */
    uint8_t l1_key[1024+3*16];                      /**< L1-HASH密钥(最大4次迭代) */
    uint8_t l2_key[4*24];                           /**< L2-HASH密钥 */
    uint8_t l3_key1[4*64];                          /**< L3-HASH密钥K1 */
    uint8_t l3_key2[4*4];                           /**< L3-HASH密钥K2 */
};

/** \brief 设置UMAC密钥
 *
 * \param ctx humac_context_t* 上下文
 * \param key const uint8_t* 密钥
 * \param key_length size_t 密钥长度，必须为16字节(AES-128)
 * \return int 0=成功
 */
int humac_set_key(humac_context_t *ctx,const uint8_t *key,size_t key_length);

/** \brief 计算UMAC标签
 *
 * \param ctx const humac_context_t* 上下文
 * \param nonce const uint8_t* 随机数(1~16字节)
 * \param nonce_length size_t 随机数长度
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param tag uint8_t* 标签输出
 * \param tag_length size_t 标签长度(4/8/12/16)
 * \return int 0=成功
 */
int humac_generate(const humac_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t *tag,size_t tag_length);

/** \brief 校验UMAC标签
 *
 * \param ctx const humac_context_t* 上下文
 * \param nonce const uint8_t* 随机数(1~16字节)
 * \param nonce_length size_t 随机数长度
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param tag const uint8_t* 待校验标签
 * \param tag_length size_t 标签长度(4/8/12/16)
 * \return int 0=校验通过，非0=失败
 */
int humac_verify(const humac_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,const uint8_t *tag,size_t tag_length);

/** \brief 一次性计算UMAC-32/64/96/128标签
 *
 * 密钥固定为16字节，nonce长度为1~16字节。
 */
int humac_32(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG32_SIZE]);
int humac_64(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG64_SIZE]);
int humac_96(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG96_SIZE]);
int humac_128(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG128_SIZE]);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HUMAC_H__
