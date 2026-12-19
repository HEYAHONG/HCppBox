/***************************************************************
 * Name:      hxmss.h
 * Purpose:   声明XMSS(RFC 8391)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * XMSS实现遵循RFC 8391,支持标准定义的12个参数集(SHA2/SHAKE, n=256/512, h=10/16/20)。
 * XMSS是有状态签名算法,同一叶节点(私钥状态)只能签名一次。
 **************************************************************/
#ifndef __HXMSS_H__
#define __HXMSS_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HXMSS_OID_SHA2_10_256   0x00000001u
#define HXMSS_OID_SHA2_16_256   0x00000002u
#define HXMSS_OID_SHA2_20_256   0x00000003u
#define HXMSS_OID_SHA2_10_512   0x00000004u
#define HXMSS_OID_SHA2_16_512   0x00000005u
#define HXMSS_OID_SHA2_20_512   0x00000006u
#define HXMSS_OID_SHAKE_10_256  0x00000007u
#define HXMSS_OID_SHAKE_16_256  0x00000008u
#define HXMSS_OID_SHAKE_20_256  0x00000009u
#define HXMSS_OID_SHAKE_10_512  0x0000000Au
#define HXMSS_OID_SHAKE_16_512  0x0000000Bu
#define HXMSS_OID_SHAKE_20_512  0x0000000Cu

#define HXMSS_OID_BYTES 4
#define HXMSS_MAX_N 64
#define HXMSS_MAX_HEIGHT 20
#define HXMSS_MAX_PUBLIC_KEY_BYTES (HXMSS_OID_BYTES+2*HXMSS_MAX_N)
#define HXMSS_MAX_PRIVATE_KEY_BYTES (HXMSS_OID_BYTES+4+4*HXMSS_MAX_N)
#define HXMSS_MAX_SIGNATURE_BYTES (4+HXMSS_MAX_N+(131+HXMSS_MAX_HEIGHT)*HXMSS_MAX_N)

/** \brief 检查XMSS OID是否支持
 *
 * \param oid uint32_t RFC 8391参数集OID
 * \return bool 是否支持
 */
bool hxmss_oid_is_supported(uint32_t oid);

/** \brief 公钥长度(OID||root||SEED)
 *
 * \param oid uint32_t 参数集OID
 * \return size_t 公钥长度,无效OID返回0
 */
size_t hxmss_public_key_size(uint32_t oid);

/** \brief 私钥长度(OID||idx(4字节大端)||SK_SEED||SK_PRF||root||PUB_SEED)
 *
 * \param oid uint32_t 参数集OID
 * \return size_t 私钥长度,无效OID返回0
 */
size_t hxmss_private_key_size(uint32_t oid);

/** \brief 签名长度(idx(4字节大端)||r||WOTS+签名||认证路径)
 *
 * \param oid uint32_t 参数集OID
 * \return size_t 签名长度,无效OID返回0
 */
size_t hxmss_signature_size(uint32_t oid);

/** \brief 生成XMSS密钥对
 *
 * 私钥中的叶序号初始化为0。
 *
 * \param oid uint32_t 参数集OID
 * \param public_key uint8_t* 公钥
 * \param public_key_length size_t 公钥缓冲区长度
 * \param private_key uint8_t* 私钥
 * \param private_key_length size_t 私钥缓冲区长度
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hxmss_keypair(uint32_t oid,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length);

/** \brief 确定性生成XMSS密钥对
 *
 * \param oid uint32_t 参数集OID
 * \param public_key uint8_t* 公钥
 * \param public_key_length size_t 公钥缓冲区长度
 * \param private_key uint8_t* 私钥
 * \param private_key_length size_t 私钥缓冲区长度
 * \param seed const uint8_t* 种子(SK_SEED||SK_PRF||PUB_SEED,共3*n字节)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hxmss_keypair_derand(uint32_t oid,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length,const uint8_t *seed);

/** \brief XMSS签名
 *
 * 成功后在私钥中递增叶序号;叶序号耗尽后签名返回失败。
 *
 * \param signature uint8_t* 签名
 * \param signature_length size_t 签名缓冲区长度
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param private_key uint8_t* 可写私钥
 * \param private_key_length size_t 私钥长度
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hxmss_sign(uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length);

/** \brief XMSS验签
 *
 * \param signature const uint8_t* 签名
 * \param signature_length size_t 签名长度
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \param public_key_length size_t 公钥长度
 * \return bool 是否通过
 */
bool hxmss_verify(const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key,size_t public_key_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HXMSS_H__
