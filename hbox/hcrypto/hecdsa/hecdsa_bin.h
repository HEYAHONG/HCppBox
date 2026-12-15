/***************************************************************
 * Name:      hecdsa_bin.h
 * Purpose:   声明二进制域曲线ECDSA/ECDH接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HECDSA_BIN_H__
#define __HECDSA_BIN_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "../hgf2m.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * 二进制域曲线:y^2+x*y=x^3+a*x^2+b,m为域扩张次数。
 * 公钥采用压缩编码0x02/0x03||X,私钥/共享密钥/坐标均采用大端、
 * 固定ceil(m/8)字节编码。签名编码为r||s,各占ceil(m/8)字节。
 */

#define HECDSA_BIN_MAX_BYTES                            (HGF2M_MAX_BYTES)
#define HECDSA_BIN_MAX_PRIVATE_KEY_SIZE                 (HECDSA_BIN_MAX_BYTES)
#define HECDSA_BIN_MAX_PUBLIC_KEY_SIZE                  (HECDSA_BIN_MAX_BYTES + 1)
#define HECDSA_BIN_MAX_PUBLIC_DECOMPRESS_KEY_SIZE       (HECDSA_BIN_MAX_BYTES * 2)
#define HECDSA_BIN_MAX_SHARED_KEY_SIZE                  (HECDSA_BIN_MAX_BYTES)
#define HECDSA_BIN_MAX_SIGNATURE_SIZE                   (HECDSA_BIN_MAX_BYTES * 2)

typedef struct hecdsa_bin_curve hecdsa_bin_curve_t;
struct hecdsa_bin_curve
{
    uint32_t m;                                     /**< 域扩张次数 */
    uint32_t bytes;                                 /**< 坐标字节数,ceil(m/8) */
    uint32_t cofactor;                              /**< 余因子h */
    const uint8_t *p;                               /**< 约减多项式,大端,bytes字节(m为8的倍数时为bytes+1字节) */
    const uint8_t *a;                               /**< 曲线系数a,大端,bytes字节 */
    const uint8_t *b;                               /**< 曲线系数b,大端,bytes字节 */
    const uint8_t *gx;                              /**< 基点G的x坐标 */
    const uint8_t *gy;                              /**< 基点G的y坐标 */
    const uint8_t *n;                               /**< 基点G的阶n */
};

extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect113r1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect113r2;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect131r1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect131r2;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect163k1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect163r1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect233k1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect233r1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect283k1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect283r1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect409k1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect409r1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect571k1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_sect571r1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb163v1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb163v2;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb163v3;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb176v1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb191v1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb191v2;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb191v3;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb208w1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb239v1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb239v2;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb239v3;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb272w1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb304w1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb359v1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2pnb368w1;
extern const hecdsa_bin_curve_t hecdsa_bin_curve_c2tnb431r1;

size_t hecdsa_bin_private_key_size(const hecdsa_bin_curve_t *curve);
size_t hecdsa_bin_public_key_size(const hecdsa_bin_curve_t *curve);
size_t hecdsa_bin_public_decompress_key_size(const hecdsa_bin_curve_t *curve);
size_t hecdsa_bin_shared_key_size(const hecdsa_bin_curve_t *curve);
size_t hecdsa_bin_signature_size(const hecdsa_bin_curve_t *curve);

/** \brief 校验曲线参数
 *
 * 校验G在曲线上、nG为无穷远点、hG不为无穷远点且(h*n)G为无穷远点。
 *
 * \param curve const hecdsa_bin_curve_t* 曲线
 * \return bool 是否通过校验
 *
 */
bool hecdsa_bin_curve_check(const hecdsa_bin_curve_t *curve);

/** \brief 由私钥推导压缩公钥
 *
 * \param curve const hecdsa_bin_curve_t* 曲线
 * \param public_key uint8_t* 公钥输出,长度为curve->bytes+1
 * \param private_key const uint8_t* 私钥,长度为curve->bytes
 * \return bool 是否成功,私钥为0或大于等于n时返回false
 *
 */
bool hecdsa_bin_public_key_from_private(const hecdsa_bin_curve_t *curve,uint8_t *public_key,const uint8_t *private_key);

/** \brief 生成密钥对
 *
 * \param curve const hecdsa_bin_curve_t* 曲线
 * \param public_key uint8_t* 公钥输出,长度为curve->bytes+1
 * \param private_key uint8_t* 私钥输出,长度为curve->bytes
 * \return bool 是否成功
 *
 */
bool hecdsa_bin_keygen(const hecdsa_bin_curve_t *curve,uint8_t *public_key,uint8_t *private_key);

/** \brief 解压公钥
 *
 * \param curve const hecdsa_bin_curve_t* 曲线
 * \param decompressed_key uint8_t* 解压结果X||Y,长度为curve->bytes*2
 * \param public_key const uint8_t* 压缩公钥,长度为curve->bytes+1
 * \return bool 是否成功,前缀、X范围或曲线方程校验失败时返回false
 *
 */
bool hecdsa_bin_public_key_decompress(const hecdsa_bin_curve_t *curve,uint8_t *decompressed_key,const uint8_t *public_key);

/** \brief 计算ECDH共享密钥
 *
 * 共享密钥为共享点的X坐标,大端、curve->bytes字节。
 *
 * \param curve const hecdsa_bin_curve_t* 曲线
 * \param shared_key uint8_t* 共享密钥输出,长度为curve->bytes
 * \param peer_public_key const uint8_t* 对方压缩公钥
 * \param private_key const uint8_t* 自己的私钥
 * \return bool 是否成功
 *
 */
bool hecdsa_bin_ecdh(const hecdsa_bin_curve_t *curve,uint8_t *shared_key,const uint8_t *peer_public_key,const uint8_t *private_key);

/** \brief ECDSA签名
 *
 * \param curve const hecdsa_bin_curve_t* 曲线
 * \param private_key const uint8_t* 私钥
 * \param hash const uint8_t* 哈希值,大端
 * \param hash_length size_t 哈希值字节数
 * \param signature uint8_t* 签名输出r||s,长度为curve->bytes*2
 * \return bool 是否成功
 *
 */
bool hecdsa_bin_sign(const hecdsa_bin_curve_t *curve,const uint8_t *private_key,const uint8_t *hash,size_t hash_length,uint8_t *signature);

/** \brief ECDSA验签
 *
 * \param curve const hecdsa_bin_curve_t* 曲线
 * \param public_key const uint8_t* 压缩公钥
 * \param hash const uint8_t* 哈希值,大端
 * \param hash_length size_t 哈希值字节数
 * \param signature const uint8_t* 签名r||s
 * \return bool 是否验证通过
 *
 */
bool hecdsa_bin_verify(const hecdsa_bin_curve_t *curve,const uint8_t *public_key,const uint8_t *hash,size_t hash_length,const uint8_t *signature);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HECDSA_BIN_H__
