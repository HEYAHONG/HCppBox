/***************************************************************
 * Name:      hecdsa128.h
 * Purpose:   声明hecdsa128接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HECDSA128_H__
#define __HECDSA128_H__
#include "stdint.h"
#include "stdlib.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HECDSA128_BYTES                                 (16)
#define HECDSA128_SHARED_KEY_SIZE                       (HECDSA128_BYTES)
#define HECDSA128_PRIVATE_KEY_SIZE                      (HECDSA128_BYTES)
#define HECDSA128_PUBLIC_KEY_SIZE                       (HECDSA128_BYTES + 1)
#define HECDSA128_PUBLIC_DECOMPRESS_KEY_SIZE            (HECDSA128_BYTES * 2)
#define HECDSA128_SIGNATURE_SIZE                        (HECDSA128_BYTES * 2)

typedef uint8_t hecdsa128_hash_t[HECDSA128_BYTES];                 /**< 哈希类型，通常采用SHA256 */
typedef uint8_t hecdsa128_shared_key_t[HECDSA128_SHARED_KEY_SIZE];
typedef uint8_t hecdsa128_private_key_t[HECDSA128_PRIVATE_KEY_SIZE];
typedef uint8_t hecdsa128_public_key_t[HECDSA128_PUBLIC_KEY_SIZE];
typedef uint8_t hecdsa128_public_decompress_key_t[HECDSA128_PUBLIC_DECOMPRESS_KEY_SIZE];
typedef uint8_t hecdsa128_signature_t[HECDSA128_SIGNATURE_SIZE];


typedef struct hecdsa128_curve  hecdsa128_curve_t;
struct hecdsa128_curve
{
    uint64_t p[((HECDSA128_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< p为大素数 */
    uint64_t a_inv[((HECDSA128_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];       /**< a的相反数,a为公式y*y=x*x*x + a*x +b 中的系数 */
    uint64_t b[((HECDSA128_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< b, a为公式y*y=x*x*x + a*x +b 中的系数 */
    uint64_t n[((HECDSA128_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< n,n为阶数,私钥的最大值 */
    uint64_t x[((HECDSA128_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< G点x坐标 */
    uint64_t y[((HECDSA128_BYTES+sizeof(uint64_t)-1)/sizeof(uint64_t))];           /**< G点y坐标 */
};



/** \brief  生成ecdsa256共享密钥
 *
 * \param curve const hecdsa128_curve_t* 曲线参数
 * \param public_key const hecdsa128_public_key_t 公钥
 * \param private_key const hecdsa128_private_key_t 私钥,注意：此处的私钥并非公钥对应的私钥，而是对方的公钥与自己的私钥
 * \param shared_key hecdsa128_shared_key_t 共享密钥
 * \return int 是否生成
 *
 */
int hecdsa128_ecdh256_keygen(const hecdsa128_curve_t *curve,const hecdsa128_public_key_t public_key, const hecdsa128_private_key_t private_key, hecdsa128_shared_key_t shared_key);


/** \brief 生成ecdsa256密钥对
 *
 * \param curve const hecdsa128_curve_t* 曲线参数
 * \param public_key hecdsa128_public_key_t 公钥
 * \param private_key hecdsa128_private_key_t 私钥,注意：私钥通过HECDSA128_RAND定义的函数(默认定义为rand)产生。
 * \return int 是否生成
 *
 */
int hecdsa128_public_key_from_private(const hecdsa128_curve_t *curve,hecdsa128_public_key_t public_key,const hecdsa128_private_key_t private_key);

int hecdsa128_keygen(const hecdsa128_curve_t *curve,hecdsa128_public_key_t public_key, hecdsa128_private_key_t private_key);

/** \brief ecdsa256解压公钥
 *
 * \param curve const hecdsa128_curve_t* 曲线参数
 * \param public_key const hecdsa128_public_key_t 公钥
 * \param public_key_decompress hecdsa128_public_decompress_key_t 解压后的公钥
 * \return int 是否解压
 *
 */
int hecdsa128_public_key_decompress(const hecdsa128_curve_t *curve,const hecdsa128_public_key_t public_key,hecdsa128_public_decompress_key_t public_key_decompress);

/** \brief 签名ecdsa256
 *
 * \param curve const hecdsa128_curve_t* 曲线参数
 * \param private_key const hecdsa128_private_key_t 私钥
 * \param hash256 const hecdsa128_hash_t hash值，256位
 * \param signature const hecdsa128_signature_t 签名
 * \return int 是否成功签名
 *
 */
int hecdsa128_sign(const hecdsa128_curve_t *curve,const hecdsa128_private_key_t private_key, const hecdsa128_hash_t hash256, hecdsa128_signature_t signature);

/** \brief 验证ecdsa256
 *
 * \param curve const hecdsa128_curve_t* 曲线参数
 * \param public_key const hecdsa128_public_key_t 公钥
 * \param hash256 const hecdsa128_hash_t hash值，256位
 * \param signature const hecdsa128_signature_t 签名
 * \return int 是否成功验证
 *
 */
int hecdsa128_verify(const hecdsa128_curve_t *curve,const hecdsa128_public_key_t public_key, const hecdsa128_hash_t hash256, const hecdsa128_signature_t signature);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HECDSA128_H__
