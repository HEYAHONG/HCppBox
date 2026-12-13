/***************************************************************
 * Name:      hsm2.h
 * Purpose:   声明hsm2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSM2_SM2_H__
#define __HSM2_SM2_H__
#include "stdint.h"
#include "stdlib.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HSM2_BYTES                                 (32)
#define HSM2_PRIVATE_KEY_SIZE                      (HSM2_BYTES)
#define HSM2_PUBLIC_KEY_SIZE                       (HSM2_BYTES * 2 + 1)
#define HSM2_PUBLIC_DECOMPRESS_KEY_SIZE            (HSM2_BYTES * 2)
#define HSM2_SIGNATURE_SIZE                        (HSM2_BYTES * 2)
#define HSM2_DIGEST_SIZE                           (HSM2_BYTES)

typedef uint8_t hsm2_digest_t[HSM2_DIGEST_SIZE];
typedef uint8_t hsm2_private_key_t[HSM2_PRIVATE_KEY_SIZE];
typedef uint8_t hsm2_public_key_t[HSM2_PUBLIC_KEY_SIZE];
typedef uint8_t hsm2_public_decompress_key_t[HSM2_PUBLIC_DECOMPRESS_KEY_SIZE];
typedef uint8_t hsm2_signature_t[HSM2_SIGNATURE_SIZE];

typedef struct hsm2_curve hsm2_curve_t;
struct hsm2_curve
{
    uint64_t p[HSM2_BYTES/sizeof(uint64_t)];           /**< p为大素数 */
    uint64_t a_inv[HSM2_BYTES/sizeof(uint64_t)];       /**< a的相反数 */
    uint64_t b[HSM2_BYTES/sizeof(uint64_t)];           /**< b */
    uint64_t n[HSM2_BYTES/sizeof(uint64_t)];           /**< n为阶数 */
    uint64_t x[HSM2_BYTES/sizeof(uint64_t)];           /**< G点x坐标 */
    uint64_t y[HSM2_BYTES/sizeof(uint64_t)];           /**< G点y坐标 */
};

extern const hsm2_curve_t hsm2_curve_sm2;

/** \brief 生成SM2密钥对
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key hsm2_public_key_t 公钥(0x04||x||y)
 * \param private_key hsm2_private_key_t 私钥
 * \return int 是否生成
 */
int hsm2_keygen(const hsm2_curve_t *curve,hsm2_public_key_t public_key,hsm2_private_key_t private_key);

/** \brief 由私钥生成公钥
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key hsm2_public_key_t 公钥(0x04||x||y)
 * \param private_key const hsm2_private_key_t 私钥
 * \return int 是否生成
 */
int hsm2_public_key_from_private(const hsm2_curve_t *curve,hsm2_public_key_t public_key,const hsm2_private_key_t private_key);

/** \brief 使用指定随机数对摘要签名
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param private_key const hsm2_private_key_t 私钥
 * \param digest const hsm2_digest_t 摘要 e
 * \param random const hsm2_private_key_t 随机数 k
 * \param signature hsm2_signature_t 签名(r||s)
 * \return int 是否成功
 */
int hsm2_sign_digest(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const hsm2_digest_t digest,const hsm2_private_key_t random,hsm2_signature_t signature);

/** \brief 使用随机数对摘要签名
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param private_key const hsm2_private_key_t 私钥
 * \param digest const hsm2_digest_t 摘要 e
 * \param signature hsm2_signature_t 签名(r||s)
 * \return int 是否成功
 */
int hsm2_sign_hash(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const hsm2_digest_t digest,hsm2_signature_t signature);

/** \brief 验证摘要签名
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key const hsm2_public_key_t 公钥(0x04||x||y)
 * \param digest const hsm2_digest_t 摘要 e
 * \param signature const hsm2_signature_t 签名(r||s)
 * \return int 是否验证通过
 */
int hsm2_verify_hash(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const hsm2_digest_t digest,const hsm2_signature_t signature);

/** \brief 计算SM2摘要 e = SM3(ZA||message)
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key const hsm2_public_key_t 公钥(0x04||x||y)
 * \param id const uint8_t* 用户ID，为NULL时使用默认ID
 * \param id_length size_t 用户ID长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param digest hsm2_digest_t 输出摘要
 * \return int 是否成功
 */
int hsm2_digest(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *id,size_t id_length,const uint8_t *message,size_t message_length,hsm2_digest_t digest);

/** \brief SM2签名
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param private_key const hsm2_private_key_t 私钥
 * \param id const uint8_t* 用户ID，为NULL时使用默认ID
 * \param id_length size_t 用户ID长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param signature hsm2_signature_t 签名(r||s)
 * \return int 是否成功
 */
int hsm2_sign(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const uint8_t *id,size_t id_length,const uint8_t *message,size_t message_length,hsm2_signature_t signature);

/** \brief SM2验证
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key const hsm2_public_key_t 公钥(0x04||x||y)
 * \param id const uint8_t* 用户ID，为NULL时使用默认ID
 * \param id_length size_t 用户ID长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param signature const hsm2_signature_t 签名(r||s)
 * \return int 是否验证通过
 */
int hsm2_verify(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *id,size_t id_length,const uint8_t *message,size_t message_length,const hsm2_signature_t signature);

/** \brief 计算SM2 ECDH共享密钥
 *
 * 共享密钥为双方点乘结果的x坐标。
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key const hsm2_public_key_t 对方公钥(0x04||x||y)
 * \param private_key const hsm2_private_key_t 己方私钥
 * \param shared_key uint8_t[HSM2_BYTES] 共享密钥
 * \return int 是否成功
 */
int hsm2_ecdh_keygen(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const hsm2_private_key_t private_key,uint8_t shared_key[HSM2_BYTES]);

/** \brief SM2公钥加密
 *
 * 密文为DER编码的SM2_Ciphertext:
 * SEQUENCE { C1x INTEGER, C1y INTEGER, C3 OCTET STRING, C2 OCTET STRING }。
 * 随机数k在[1,n-1]内生成。
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key const hsm2_public_key_t 公钥(0x04||x||y)
 * \param message const uint8_t* 明文
 * \param message_length size_t 明文长度
 * \param ciphertext uint8_t* 密文输出
 * \param ciphertext_length size_t* 输入为密文缓冲区容量,输出为密文长度
 * \return int 是否成功
 */
int hsm2_encrypt(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *message,size_t message_length,uint8_t *ciphertext,size_t *ciphertext_length);

/** \brief SM2公钥加密(指定随机数)
 *
 * 用于测试与确定性向量,random为标量k的大端编码,要求1<=k<=n-1。
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param public_key const hsm2_public_key_t 公钥(0x04||x||y)
 * \param message const uint8_t* 明文
 * \param message_length size_t 明文长度
 * \param random const hsm2_private_key_t 随机数k
 * \param ciphertext uint8_t* 密文输出
 * \param ciphertext_length size_t* 输入为密文缓冲区容量,输出为密文长度
 * \return int 是否成功
 */
int hsm2_encrypt_with_random(const hsm2_curve_t *curve,const hsm2_public_key_t public_key,const uint8_t *message,size_t message_length,const hsm2_private_key_t random,uint8_t *ciphertext,size_t *ciphertext_length);

/** \brief SM2私钥解密
 *
 * 解密失败时不区分具体原因,统一返回失败。
 *
 * \param curve const hsm2_curve_t* 曲线参数，为NULL时使用默认曲线
 * \param private_key const hsm2_private_key_t 私钥
 * \param ciphertext const uint8_t* DER编码的SM2_Ciphertext
 * \param ciphertext_length size_t 密文长度
 * \param message uint8_t* 明文输出
 * \param message_length size_t* 输入为明文缓冲区容量,输出为明文长度
 * \return int 是否成功
 */
int hsm2_decrypt(const hsm2_curve_t *curve,const hsm2_private_key_t private_key,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *message,size_t *message_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSM2_SM2_H__
