/***************************************************************
 * Name:      hcmac.h
 * Purpose:   声明hcmac接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCMAC_H__
#define __HCMAC_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "haes.h"
#include "hdes.h"

/*
 * 本文件提供AES-CMAC（RFC 4493）与DES3-CMAC消息认证功能，
 * AES-CMAC支持AES-128/192/256，DES3-CMAC使用24字节密钥的DES-EDE3。
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HCMAC_BLOCK_SIZE 16

typedef uint8_t hcmac_t[HCMAC_BLOCK_SIZE];

typedef struct hcmac_context hcmac_context_t;
struct hcmac_context
{
    haes_key_t key;                         /**< AES加密密钥 */
    uint8_t k1[HCMAC_BLOCK_SIZE];           /**< 子密钥K1 */
    uint8_t k2[HCMAC_BLOCK_SIZE];           /**< 子密钥K2 */
    uint8_t state[HCMAC_BLOCK_SIZE];        /**< CMAC状态 */
    uint8_t buffer[HCMAC_BLOCK_SIZE];       /**< 未处理完的分组 */
    size_t used;                            /**< 未处理完的分组字节数 */
    bool initialized;                       /**< 是否已初始化 */
};

/** \brief CMAC起始
 *
 * \param ctx hcmac_context_t* CMAC上下文
 * \param key const uint8_t* 密钥
 * \param key_len size_t 密钥长度，必须为16、24或32字节
 * \return int 0=未出错
 *
 */
int hcmac_starts(hcmac_context_t *ctx,const uint8_t *key,size_t key_len);

/** \brief CMAC更新
 *
 * \param ctx hcmac_context_t* CMAC上下文
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \return int 0=未出错
 *
 */
int hcmac_update(hcmac_context_t *ctx,const uint8_t *message,size_t message_len);

/** \brief CMAC完成
 *
 * \param ctx hcmac_context_t* CMAC上下文，完成后上下文被清零
 * \param mac hcmac_t 消息认证码
 * \return int 0=未出错
 *
 */
int hcmac_finish(hcmac_context_t *ctx,hcmac_t mac);

/** \brief CMAC计算
 *
 * \param key const uint8_t* 密钥
 * \param key_len size_t 密钥长度，必须为16、24或32字节
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \param mac hcmac_t 消息认证码
 * \return int 0=未出错
 *
 */
int hcmac(const uint8_t *key,size_t key_len,const uint8_t *message,size_t message_len,hcmac_t mac);

#define HCMAC_DES3_BLOCK_SIZE 8
#define HCMAC_DES3_KEY_SIZE 24

typedef uint8_t hcmac_des3_t[HCMAC_DES3_BLOCK_SIZE];

typedef struct hcmac_des3_context hcmac_des3_context_t;
struct hcmac_des3_context
{
    hdes3_key_t key;                        /**< DES-EDE3加密密钥 */
    uint8_t k1[HCMAC_DES3_BLOCK_SIZE];      /**< 子密钥K1 */
    uint8_t k2[HCMAC_DES3_BLOCK_SIZE];      /**< 子密钥K2 */
    uint8_t state[HCMAC_DES3_BLOCK_SIZE];   /**< CMAC状态 */
    uint8_t buffer[HCMAC_DES3_BLOCK_SIZE];  /**< 未处理完的分组 */
    size_t used;                            /**< 未处理完的分组字节数 */
    bool initialized;                       /**< 是否已初始化 */
};

/** \brief DES3-CMAC起始
 *
 * \param ctx hcmac_des3_context_t* CMAC上下文
 * \param key const uint8_t* 密钥
 * \param key_len size_t 密钥长度，必须为24字节（DES-EDE3）
 * \return int 0=未出错
 *
 */
int hcmac_des3_starts(hcmac_des3_context_t *ctx,const uint8_t *key,size_t key_len);

/** \brief DES3-CMAC更新
 *
 * \param ctx hcmac_des3_context_t* CMAC上下文
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \return int 0=未出错
 *
 */
int hcmac_des3_update(hcmac_des3_context_t *ctx,const uint8_t *message,size_t message_len);

/** \brief DES3-CMAC完成
 *
 * \param ctx hcmac_des3_context_t* CMAC上下文，完成后上下文被清零
 * \param mac hcmac_des3_t 消息认证码
 * \return int 0=未出错
 *
 */
int hcmac_des3_finish(hcmac_des3_context_t *ctx,hcmac_des3_t mac);

/** \brief DES3-CMAC计算
 *
 * \param key const uint8_t* 密钥
 * \param key_len size_t 密钥长度，必须为24字节（DES-EDE3）
 * \param message const uint8_t* 消息
 * \param message_len size_t 消息长度
 * \param mac hcmac_des3_t 消息认证码
 * \return int 0=未出错
 *
 */
int hcmac_des3(const uint8_t *key,size_t key_len,const uint8_t *message,size_t message_len,hcmac_des3_t mac);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HCMAC_H__
