/***************************************************************
 * Name:      hgmac.h
 * Purpose:   声明hgmac接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HGMAC_H__
#define __HGMAC_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "haes.h"

/*
 * 本文件提供基于AES-GCM的GMAC消息认证功能，支持AES-128/192/256。
 * GMAC只认证附加数据（AAD），不处理明文，标签长度为16字节。
 */

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HGMAC_BLOCK_SIZE 16
#define HGMAC_TAG_SIZE 16

typedef uint8_t hgmac_tag_t[HGMAC_TAG_SIZE];

typedef struct hgmac_context hgmac_context_t;
struct hgmac_context
{
    haes_key_t key;                         /**< AES加密密钥 */
    uint8_t h[HGMAC_BLOCK_SIZE];            /**< GHASH子密钥 */
    uint8_t j0[HGMAC_BLOCK_SIZE];           /**< GCM初始计数器 */
    uint8_t y[HGMAC_BLOCK_SIZE];            /**< GHASH状态 */
    uint8_t buffer[HGMAC_BLOCK_SIZE];       /**< 未处理完的分组 */
    uint64_t aad_length;                    /**< 已认证的AAD字节数 */
    size_t used;                            /**< 未处理完的分组字节数 */
    bool initialized;                       /**< 是否已初始化 */
};

/** \brief GMAC起始
 *
 * \param ctx hgmac_context_t* GMAC上下文
 * \param key const uint8_t* 密钥
 * \param key_length size_t 密钥长度，必须为16、24或32字节
 * \param iv const uint8_t* IV
 * \param iv_length size_t IV长度，必须大于0
 * \return int 0=未出错
 *
 */
int hgmac_starts(hgmac_context_t *ctx,const uint8_t *key,size_t key_length,const uint8_t *iv,size_t iv_length);

/** \brief GMAC更新AAD
 *
 * \param ctx hgmac_context_t* GMAC上下文
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \return int 0=未出错
 *
 */
int hgmac_update(hgmac_context_t *ctx,const uint8_t *aad,size_t aad_length);

/** \brief GMAC完成
 *
 * \param ctx hgmac_context_t* GMAC上下文，完成后上下文被清零
 * \param tag hgmac_tag_t 认证标签
 * \return int 0=未出错
 *
 */
int hgmac_finish(hgmac_context_t *ctx,hgmac_tag_t tag);

/** \brief GMAC计算
 *
 * \param key const uint8_t* 密钥
 * \param key_length size_t 密钥长度，必须为16、24或32字节
 * \param iv const uint8_t* IV
 * \param iv_length size_t IV长度，必须大于0
 * \param aad const uint8_t* 附加认证数据
 * \param aad_length size_t 附加认证数据长度
 * \param tag hgmac_tag_t 认证标签
 * \return int 0=未出错
 *
 */
int hgmac(const uint8_t *key,size_t key_length,const uint8_t *iv,size_t iv_length,const uint8_t *aad,size_t aad_length,hgmac_tag_t tag);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HGMAC_H__
