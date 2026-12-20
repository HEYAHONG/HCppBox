/***************************************************************
 * Name:      hfalcon.h
 * Purpose:   声明Falcon接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * Falcon实现遵循Falcon标准参考实现(Falcon v1.2),
 * 支持Falcon-512与Falcon-1024参数集与压缩签名格式。
 **************************************************************/
#ifndef __HFALCON_H__
#define __HFALCON_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HFALCON_512_PUBLIC_KEY_BYTES   897
#define HFALCON_512_SECRET_KEY_BYTES   1281
#define HFALCON_512_SIGNATURE_BYTES    752
#define HFALCON_512_KEYPAIR_COINS_BYTES 48
#define HFALCON_512_SIGN_COINS_BYTES   88

#define HFALCON_1024_PUBLIC_KEY_BYTES  1793
#define HFALCON_1024_SECRET_KEY_BYTES  2305
#define HFALCON_1024_SIGNATURE_BYTES   1462
#define HFALCON_1024_KEYPAIR_COINS_BYTES 48
#define HFALCON_1024_SIGN_COINS_BYTES  88

/** \brief Falcon参数集 */
typedef enum hfalcon_algorithm
{
    HFALCON_512 = 0,
    HFALCON_1024
} hfalcon_algorithm_t;

/** \brief 获取公钥长度
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \return size_t 公钥长度,算法无效时返回0
 */
size_t hfalcon_public_key_size(hfalcon_algorithm_t algorithm);

/** \brief 获取私钥长度
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \return size_t 私钥长度,算法无效时返回0
 */
size_t hfalcon_secret_key_size(hfalcon_algorithm_t algorithm);

/** \brief 获取签名最大长度
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \return size_t 压缩签名最大长度,算法无效时返回0
 */
size_t hfalcon_signature_size(hfalcon_algorithm_t algorithm);

/** \brief 获取密钥生成确定性随机种子长度
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \return size_t 随机种子长度(SHAKE256种子),算法无效时返回0
 */
size_t hfalcon_keypair_coins_size(hfalcon_algorithm_t algorithm);

/** \brief 获取签名确定性随机种子长度
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \return size_t 随机种子长度(nonce(40字节)||SHAKE256种子(48字节)),算法无效时返回0
 */
size_t hfalcon_sign_coins_size(hfalcon_algorithm_t algorithm);

/** \brief 生成Falcon密钥对
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \param public_key uint8_t* 公钥(hfalcon_public_key_size)
 * \param secret_key uint8_t* 私钥(hfalcon_secret_key_size)
 * \return bool 是否成功,失败时清零输出
 */
bool hfalcon_keypair(hfalcon_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key);

/** \brief 确定性生成Falcon密钥对
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param coins const uint8_t* 随机种子(hfalcon_keypair_coins_size),作为SHAKE256种子
 * \return bool 是否成功,失败时清零输出
 */
bool hfalcon_keypair_derand(hfalcon_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins);

/** \brief 由Falcon私钥导出公钥
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \param public_key uint8_t* 公钥(hfalcon_public_key_size)
 * \param secret_key const uint8_t* 私钥(hfalcon_secret_key_size)
 * \return bool 是否成功,失败时清零公钥输出
 */
bool hfalcon_public_key_from_secret(hfalcon_algorithm_t algorithm,uint8_t *public_key,const uint8_t *secret_key);

/** \brief Falcon签名
 *
 * 签名采用标准压缩格式:头部字节(0x30+logn)||nonce(40字节)||压缩签名值。
 * 签名缓冲区需至少为hfalcon_signature_size字节。
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \param signature uint8_t* 签名(hfalcon_signature_size)
 * \param signature_length size_t* 实际签名长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零签名输出并设长度为0
 */
bool hfalcon_sign(hfalcon_algorithm_t algorithm,uint8_t *signature,size_t *signature_length,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief 确定性Falcon签名
 *
 * 随机种子语义与标准参考实现NIST KAT随机流一致:
 * 前40字节为签名nonce,后48字节作为SHAKE256种子驱动高斯采样。
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \param signature uint8_t* 签名
 * \param signature_length size_t* 实际签名长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param coins const uint8_t* 随机种子(hfalcon_sign_coins_size)
 * \return bool 是否成功,失败时清零签名输出并设长度为0
 */
bool hfalcon_sign_derand(hfalcon_algorithm_t algorithm,uint8_t *signature,size_t *signature_length,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *coins);

/** \brief Falcon签名验证
 *
 * \param algorithm hfalcon_algorithm_t 算法
 * \param signature const uint8_t* 签名
 * \param signature_length size_t 签名长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 签名是否有效
 */
bool hfalcon_verify(hfalcon_algorithm_t algorithm,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key);

#ifdef __cplusplus
}
#endif

#endif // __HFALCON_H__
