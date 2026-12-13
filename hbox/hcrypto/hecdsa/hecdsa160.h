/***************************************************************
 * Name:      hecdsa160.h
 * Purpose:   声明hecdsa160接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HECDSA160_H__
#define __HECDSA160_H__
#include "stdint.h"
#include "stdlib.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HECDSA160_BYTES                                 (20)
#define HECDSA160_MAX_BYTES                             (HECDSA160_BYTES + 1)   /**< r/s最大编码字节数,曲线阶n可能为161位 */
#define HECDSA160_SHARED_KEY_SIZE                       (HECDSA160_BYTES)
#define HECDSA160_PRIVATE_KEY_SIZE                      (HECDSA160_BYTES)
#define HECDSA160_PUBLIC_KEY_SIZE                       (HECDSA160_BYTES + 1)
#define HECDSA160_PUBLIC_DECOMPRESS_KEY_SIZE            (HECDSA160_BYTES * 2)
#define HECDSA160_SIGNATURE_SIZE                        (HECDSA160_BYTES * 2)
#define HECDSA160_SIGNATURE_EX_SIZE                     (HECDSA160_MAX_BYTES * 2)  /**< 扩展签名长度,r与s各HECDSA160_MAX_BYTES字节 */

typedef uint8_t hecdsa160_hash_t[HECDSA160_BYTES];                 /**< 哈希类型，通常采用SHA256 */
typedef uint8_t hecdsa160_shared_key_t[HECDSA160_SHARED_KEY_SIZE];
typedef uint8_t hecdsa160_private_key_t[HECDSA160_PRIVATE_KEY_SIZE];
typedef uint8_t hecdsa160_public_key_t[HECDSA160_PUBLIC_KEY_SIZE];
typedef uint8_t hecdsa160_public_decompress_key_t[HECDSA160_PUBLIC_DECOMPRESS_KEY_SIZE];
typedef uint8_t hecdsa160_signature_t[HECDSA160_SIGNATURE_SIZE];
typedef uint8_t hecdsa160_signature_ex_t[HECDSA160_SIGNATURE_EX_SIZE];


typedef struct hecdsa160_curve  hecdsa160_curve_t;
struct hecdsa160_curve
{
    uint64_t p[((HECDSA160_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< p为大素数 */
    uint64_t a_inv[((HECDSA160_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];       /**< a的相反数,a为公式y*y=x*x*x + a*x +b 中的系数 */
    uint64_t b[((HECDSA160_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< b, a为公式y*y=x*x*x + a*x +b 中的系数 */
    uint64_t n[((HECDSA160_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< n,n为阶数,私钥的最大值 */
    uint64_t x[((HECDSA160_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< G点x坐标 */
    uint64_t y[((HECDSA160_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< G点y坐标 */
};



/** \brief  生成ecdsa256共享密钥
 *
 * \param curve const hecdsa160_curve_t* 曲线参数
 * \param public_key const hecdsa160_public_key_t 公钥
 * \param private_key const hecdsa160_private_key_t 私钥,注意：此处的私钥并非公钥对应的私钥，而是对方的公钥与自己的私钥
 * \param shared_key hecdsa160_shared_key_t 共享密钥
 * \return int 是否生成
 *
 */
int hecdsa160_ecdh256_keygen(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key, const hecdsa160_private_key_t private_key, hecdsa160_shared_key_t shared_key);


/** \brief 生成ecdsa256密钥对
 *
 * \param curve const hecdsa160_curve_t* 曲线参数
 * \param public_key hecdsa160_public_key_t 公钥
 * \param private_key hecdsa160_private_key_t 私钥,注意：私钥通过HECDSA160_RAND定义的函数(默认定义为rand)产生。
 * \return int 是否生成
 *
 */
int hecdsa160_public_key_from_private(const hecdsa160_curve_t *curve,hecdsa160_public_key_t public_key,const hecdsa160_private_key_t private_key);

int hecdsa160_keygen(const hecdsa160_curve_t *curve,hecdsa160_public_key_t public_key, hecdsa160_private_key_t private_key);

/** \brief ecdsa256解压公钥
 *
 * \param curve const hecdsa160_curve_t* 曲线参数
 * \param public_key const hecdsa160_public_key_t 公钥
 * \param public_key_decompress hecdsa160_public_decompress_key_t 解压后的公钥
 * \return int 是否解压
 *
 */
int hecdsa160_public_key_decompress(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key,hecdsa160_public_decompress_key_t public_key_decompress);

/** \brief 签名ecdsa(固定20字节r/s)
 *
 * 说明：签名按r||s定长编码，各HECDSA160_BYTES(20)字节，适用于阶n不超过160位的曲线。
 * 若曲线阶n超过160位(如secp160k1/r1/r2的阶为161位)，请优先使用hecdsa160_sign_ex；
 * 本接口在r或s无法用20字节表示时会重新选择k，不会静默截断。
 *
 * \param curve const hecdsa160_curve_t* 曲线参数
 * \param private_key const hecdsa160_private_key_t 私钥
 * \param hash256 const hecdsa160_hash_t hash值，160位
 * \param signature const hecdsa160_signature_t 签名
 * \return int 是否成功签名
 *
 */
int hecdsa160_sign(const hecdsa160_curve_t *curve,const hecdsa160_private_key_t private_key, const hecdsa160_hash_t hash256, hecdsa160_signature_t signature);

/** \brief 签名ecdsa(扩展，r/s各HECDSA160_MAX_BYTES字节)
 *
 * 支持任意长度的哈希，按FIPS 186-4截断为曲线阶n的位数(161/160位)；
 * 签名按r||s定长编码，各HECDSA160_MAX_BYTES(21)字节，可完整表示161位阶下的r/s。
 *
 * \param curve const hecdsa160_curve_t* 曲线参数
 * \param private_key const hecdsa160_private_key_t 私钥
 * \param hash const uint8_t* 哈希
 * \param hash_length size_t 哈希长度，必须大于0
 * \param signature hecdsa160_signature_ex_t 签名
 * \return int 是否成功签名
 *
 */
int hecdsa160_sign_ex(const hecdsa160_curve_t *curve,const hecdsa160_private_key_t private_key,const uint8_t *hash,size_t hash_length,hecdsa160_signature_ex_t signature);

/** \brief 验证ecdsa(固定20字节r/s)
 *
 * \param curve const hecdsa160_curve_t* 曲线参数
 * \param public_key const hecdsa160_public_key_t 公钥
 * \param hash256 const hecdsa160_hash_t hash值，160位
 * \param signature const hecdsa160_signature_t 签名
 * \return int 是否成功验证
 *
 */
int hecdsa160_verify(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key, const hecdsa160_hash_t hash256, const hecdsa160_signature_t signature);

/** \brief 验证ecdsa(扩展，r/s各HECDSA160_MAX_BYTES字节)
 *
 * 哈希按FIPS 186-4截断为曲线阶n的位数(161/160位)。
 *
 * \param curve const hecdsa160_curve_t* 曲线参数
 * \param public_key const hecdsa160_public_key_t 公钥
 * \param hash const uint8_t* 哈希
 * \param hash_length size_t 哈希长度，必须大于0
 * \param signature const hecdsa160_signature_ex_t 签名
 * \return int 是否成功验证
 *
 */
int hecdsa160_verify_ex(const hecdsa160_curve_t *curve,const hecdsa160_public_key_t public_key,const uint8_t *hash,size_t hash_length,const hecdsa160_signature_ex_t signature);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HECDSA160_H__
