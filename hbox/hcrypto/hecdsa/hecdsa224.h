/***************************************************************
 * Name:      hecdsa224.h
 * Purpose:   声明hecdsa224接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HECDSA224_H__
#define __HECDSA224_H__
#include "stdint.h"
#include "stdlib.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HECDSA224_BYTES                                 (28)
#define HECDSA224_MAX_BYTES                             (HECDSA224_BYTES + 1)   /**< r/s最大编码字节数,曲线阶n可能为225位 */
#define HECDSA224_SHARED_KEY_SIZE                       (HECDSA224_BYTES)
#define HECDSA224_PRIVATE_KEY_SIZE                      (HECDSA224_BYTES)
#define HECDSA224_PUBLIC_KEY_SIZE                       (HECDSA224_BYTES + 1)
#define HECDSA224_PUBLIC_DECOMPRESS_KEY_SIZE            (HECDSA224_BYTES * 2)
#define HECDSA224_SIGNATURE_SIZE                        (HECDSA224_BYTES * 2)
#define HECDSA224_SIGNATURE_EX_SIZE                     (HECDSA224_MAX_BYTES * 2)  /**< 扩展签名长度,r与s各HECDSA224_MAX_BYTES字节 */

typedef uint8_t hecdsa224_hash_t[HECDSA224_BYTES];                 /**< 哈希类型，通常采用SHA256 */
typedef uint8_t hecdsa224_shared_key_t[HECDSA224_SHARED_KEY_SIZE];
typedef uint8_t hecdsa224_private_key_t[HECDSA224_PRIVATE_KEY_SIZE];
typedef uint8_t hecdsa224_public_key_t[HECDSA224_PUBLIC_KEY_SIZE];
typedef uint8_t hecdsa224_public_decompress_key_t[HECDSA224_PUBLIC_DECOMPRESS_KEY_SIZE];
typedef uint8_t hecdsa224_signature_t[HECDSA224_SIGNATURE_SIZE];
typedef uint8_t hecdsa224_signature_ex_t[HECDSA224_SIGNATURE_EX_SIZE];


typedef struct hecdsa224_curve  hecdsa224_curve_t;
struct hecdsa224_curve
{
    uint64_t p[((HECDSA224_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< p为大素数 */
    uint64_t a_inv[((HECDSA224_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];       /**< a的相反数,a为公式y*y=x*x*x + a*x +b 中的系数 */
    uint64_t b[((HECDSA224_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< b, a为公式y*y=x*x*x + a*x +b 中的系数 */
    uint64_t n[((HECDSA224_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< n,n为阶数,私钥的最大值 */
    uint64_t x[((HECDSA224_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< G点x坐标 */
    uint64_t y[((HECDSA224_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< G点y坐标 */
};



/** \brief  生成ecdsa256共享密钥
 *
 * \param curve const hecdsa224_curve_t* 曲线参数
 * \param public_key const hecdsa224_public_key_t 公钥
 * \param private_key const hecdsa224_private_key_t 私钥,注意：此处的私钥并非公钥对应的私钥，而是对方的公钥与自己的私钥
 * \param shared_key hecdsa224_shared_key_t 共享密钥
 * \return int 是否生成
 *
 */
int hecdsa224_ecdh256_keygen(const hecdsa224_curve_t *curve,const hecdsa224_public_key_t public_key, const hecdsa224_private_key_t private_key, hecdsa224_shared_key_t shared_key);


/** \brief 生成ecdsa256密钥对
 *
 * \param curve const hecdsa224_curve_t* 曲线参数
 * \param public_key hecdsa224_public_key_t 公钥
 * \param private_key hecdsa224_private_key_t 私钥,注意：私钥通过HECDSA224_RAND定义的函数(默认定义为rand)产生。
 * \return int 是否生成
 *
 */
int hecdsa224_public_key_from_private(const hecdsa224_curve_t *curve,hecdsa224_public_key_t public_key,const hecdsa224_private_key_t private_key);

int hecdsa224_keygen(const hecdsa224_curve_t *curve,hecdsa224_public_key_t public_key, hecdsa224_private_key_t private_key);

/** \brief ecdsa256解压公钥
 *
 * \param curve const hecdsa224_curve_t* 曲线参数
 * \param public_key const hecdsa224_public_key_t 公钥
 * \param public_key_decompress hecdsa224_public_decompress_key_t 解压后的公钥
 * \return int 是否解压
 *
 */
int hecdsa224_public_key_decompress(const hecdsa224_curve_t *curve,const hecdsa224_public_key_t public_key,hecdsa224_public_decompress_key_t public_key_decompress);

/** \brief 签名ecdsa(固定28字节r/s)
 *
 * 说明：签名按r||s定长编码，各HECDSA224_BYTES(28)字节，适用于阶n不超过224位的曲线。
 * 若曲线阶n超过224位(如secp224k1的阶为225位)，请优先使用hecdsa224_sign_ex；
 * 本接口在r或s无法用28字节表示时会重新选择k，不会静默截断。
 *
 * \param curve const hecdsa224_curve_t* 曲线参数
 * \param private_key const hecdsa224_private_key_t 私钥
 * \param hash256 const hecdsa224_hash_t hash值，224位
 * \param signature const hecdsa224_signature_t 签名
 * \return int 是否成功签名
 *
 */
int hecdsa224_sign(const hecdsa224_curve_t *curve,const hecdsa224_private_key_t private_key, const hecdsa224_hash_t hash256, hecdsa224_signature_t signature);

/** \brief 签名ecdsa(扩展，r/s各HECDSA224_MAX_BYTES字节)
 *
 * 支持任意长度的哈希，按FIPS 186-4截断为曲线阶n的位数(225/224位)；
 * 签名按r||s定长编码，各HECDSA224_MAX_BYTES(29)字节，可完整表示225位阶下的r/s。
 *
 * \param curve const hecdsa224_curve_t* 曲线参数
 * \param private_key const hecdsa224_private_key_t 私钥
 * \param hash const uint8_t* 哈希
 * \param hash_length size_t 哈希长度，必须大于0
 * \param signature hecdsa224_signature_ex_t 签名
 * \return int 是否成功签名
 *
 */
int hecdsa224_sign_ex(const hecdsa224_curve_t *curve,const hecdsa224_private_key_t private_key,const uint8_t *hash,size_t hash_length,hecdsa224_signature_ex_t signature);

/** \brief 验证ecdsa(固定28字节r/s)
 *
 * \param curve const hecdsa224_curve_t* 曲线参数
 * \param public_key const hecdsa224_public_key_t 公钥
 * \param hash256 const hecdsa224_hash_t hash值，224位
 * \param signature const hecdsa224_signature_t 签名
 * \return int 是否成功验证
 *
 */
int hecdsa224_verify(const hecdsa224_curve_t *curve,const hecdsa224_public_key_t public_key, const hecdsa224_hash_t hash256, const hecdsa224_signature_t signature);

/** \brief 验证ecdsa(扩展，r/s各HECDSA224_MAX_BYTES字节)
 *
 * 哈希按FIPS 186-4截断为曲线阶n的位数(225/224位)。
 *
 * \param curve const hecdsa224_curve_t* 曲线参数
 * \param public_key const hecdsa224_public_key_t 公钥
 * \param hash const uint8_t* 哈希
 * \param hash_length size_t 哈希长度，必须大于0
 * \param signature const hecdsa224_signature_ex_t 签名
 * \return int 是否成功验证
 *
 */
int hecdsa224_verify_ex(const hecdsa224_curve_t *curve,const hecdsa224_public_key_t public_key,const uint8_t *hash,size_t hash_length,const hecdsa224_signature_ex_t signature);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HECDSA224_H__
