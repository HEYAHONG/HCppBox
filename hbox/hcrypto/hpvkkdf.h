/***************************************************************
 * Name:      hpvkkdf.h
 * Purpose:   声明PVK KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPVKKDF_H__
#define __HPVKKDF_H__
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief PVK KDF摘要
 */
typedef enum hpvkkdf_hash
{
    HPVKKDF_HASH_MD4    =   1,  /**< MD4 */
    HPVKKDF_HASH_MD5    =   2,  /**< MD5 */
    HPVKKDF_HASH_SHA1   =   3   /**< SHA-1 */
} hpvkkdf_hash_t;

/** \brief PVK KDF(微软PVK私钥文件)
 *
 * 输出为Hash(salt||password)。
 *
 * \param hash hpvkkdf_hash_t 摘要
 * \param password const uint8_t* 口令
 * \param password_length size_t 口令长度
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param output uint8_t* 输出
 * \param output_length size_t 输出长度,必须等于摘要长度
 * \return int 0=成功,-1=参数错误
 */
int hpvkkdf(hpvkkdf_hash_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPVKKDF_H__
