/***************************************************************
 * Name:      hmlxkem.h
 * Purpose:   声明混合KEM(EC/X448 + ML-KEM)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * 混合组合方式与OpenSSL providers/implementations/kem/mlx_kem.c
 * 以及draft-ietf-tls-hybrid-design一致：公钥、私钥、密文按分量
 * 顺序拼接，共享密钥为两个分量共享密钥的拼接。
 **************************************************************/
#ifndef __HMLXKEM_H__
#define __HMLXKEM_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C" {
#endif

/** \brief 混合KEM算法 */
typedef enum hmlxkem_algorithm
{
    /** SecP256r1 + ML-KEM-512，公钥/私钥/密文为EC分量在前 */
    HMLXKEM_SECP256R1_MLKEM512 = 0,
    /** SecP256r1 + ML-KEM-768，公钥/私钥/密文为EC分量在前 */
    HMLXKEM_SECP256R1_MLKEM768,
    /** SecP384r1 + ML-KEM-1024，公钥/私钥/密文为EC分量在前 */
    HMLXKEM_SECP384R1_MLKEM1024,
    /** MLKEM1024X448（旧名X448MLKEM1024），公钥/私钥/密文为ML-KEM分量在前 */
    HMLXKEM_X448_MLKEM1024,
    /** MLKEM1024X448主名称别名（与HMLXKEM_X448_MLKEM1024同值） */
    HMLXKEM_MLKEM1024_X448 = HMLXKEM_X448_MLKEM1024,
    /** curveSM2 + ML-KEM-768，公钥/私钥/密文为EC分量在前 */
    HMLXKEM_CURVESM2_MLKEM768,
    /** X25519 + ML-KEM-768，公钥/私钥/密文为ML-KEM分量在前 */
    HMLXKEM_X25519_MLKEM768,
    /** ML-KEM-512 + X25519，公钥/私钥/密文为ML-KEM分量在前 */
    HMLXKEM_MLKEM512_X25519,
} hmlxkem_algorithm_t;

/* SecP256r1MLKEM512：65字节SEC1公钥 || 800字节ML-KEM-512公钥 */
#define HMLXKEM_SECP256R1_MLKEM512_EC_PUBLIC_KEY_BYTES      65
#define HMLXKEM_SECP256R1_MLKEM512_EC_PRIVATE_KEY_BYTES     32
#define HMLXKEM_SECP256R1_MLKEM512_MLKEM_PUBLIC_KEY_BYTES   800
#define HMLXKEM_SECP256R1_MLKEM512_MLKEM_SECRET_KEY_BYTES   1632
#define HMLXKEM_SECP256R1_MLKEM512_MLKEM_CIPHERTEXT_BYTES   768
#define HMLXKEM_SECP256R1_MLKEM512_PUBLIC_KEY_BYTES         (HMLXKEM_SECP256R1_MLKEM512_EC_PUBLIC_KEY_BYTES + HMLXKEM_SECP256R1_MLKEM512_MLKEM_PUBLIC_KEY_BYTES)
#define HMLXKEM_SECP256R1_MLKEM512_SECRET_KEY_BYTES         (HMLXKEM_SECP256R1_MLKEM512_EC_PRIVATE_KEY_BYTES + HMLXKEM_SECP256R1_MLKEM512_MLKEM_SECRET_KEY_BYTES)
#define HMLXKEM_SECP256R1_MLKEM512_CIPHERTEXT_BYTES         (HMLXKEM_SECP256R1_MLKEM512_EC_PUBLIC_KEY_BYTES + HMLXKEM_SECP256R1_MLKEM512_MLKEM_CIPHERTEXT_BYTES)
#define HMLXKEM_SECP256R1_MLKEM512_SHARED_SECRET_BYTES      (32 + 32)
#define HMLXKEM_SECP256R1_MLKEM512_MLKEM_KEYPAIR_COINS_BYTES 64
#define HMLXKEM_SECP256R1_MLKEM512_MLKEM_ENCAPS_COINS_BYTES  32

/* SecP256r1MLKEM768：65字节SEC1公钥 || 1184字节ML-KEM-768公钥 */
#define HMLXKEM_SECP256R1_MLKEM768_EC_PUBLIC_KEY_BYTES      65
#define HMLXKEM_SECP256R1_MLKEM768_EC_PRIVATE_KEY_BYTES     32
#define HMLXKEM_SECP256R1_MLKEM768_MLKEM_PUBLIC_KEY_BYTES   1184
#define HMLXKEM_SECP256R1_MLKEM768_MLKEM_SECRET_KEY_BYTES   2400
#define HMLXKEM_SECP256R1_MLKEM768_MLKEM_CIPHERTEXT_BYTES   1088
#define HMLXKEM_SECP256R1_MLKEM768_PUBLIC_KEY_BYTES         (HMLXKEM_SECP256R1_MLKEM768_EC_PUBLIC_KEY_BYTES + HMLXKEM_SECP256R1_MLKEM768_MLKEM_PUBLIC_KEY_BYTES)
#define HMLXKEM_SECP256R1_MLKEM768_SECRET_KEY_BYTES         (HMLXKEM_SECP256R1_MLKEM768_EC_PRIVATE_KEY_BYTES + HMLXKEM_SECP256R1_MLKEM768_MLKEM_SECRET_KEY_BYTES)
#define HMLXKEM_SECP256R1_MLKEM768_CIPHERTEXT_BYTES         (HMLXKEM_SECP256R1_MLKEM768_EC_PUBLIC_KEY_BYTES + HMLXKEM_SECP256R1_MLKEM768_MLKEM_CIPHERTEXT_BYTES)
#define HMLXKEM_SECP256R1_MLKEM768_SHARED_SECRET_BYTES      (32 + 32)
#define HMLXKEM_SECP256R1_MLKEM768_MLKEM_KEYPAIR_COINS_BYTES 64
#define HMLXKEM_SECP256R1_MLKEM768_MLKEM_ENCAPS_COINS_BYTES  32

/* SecP384r1MLKEM1024：97字节SEC1公钥 || 1568字节ML-KEM-1024公钥 */
#define HMLXKEM_SECP384R1_MLKEM1024_EC_PUBLIC_KEY_BYTES      97
#define HMLXKEM_SECP384R1_MLKEM1024_EC_PRIVATE_KEY_BYTES     48
#define HMLXKEM_SECP384R1_MLKEM1024_MLKEM_PUBLIC_KEY_BYTES   1568
#define HMLXKEM_SECP384R1_MLKEM1024_MLKEM_SECRET_KEY_BYTES   3168
#define HMLXKEM_SECP384R1_MLKEM1024_MLKEM_CIPHERTEXT_BYTES   1568
#define HMLXKEM_SECP384R1_MLKEM1024_PUBLIC_KEY_BYTES         (HMLXKEM_SECP384R1_MLKEM1024_EC_PUBLIC_KEY_BYTES + HMLXKEM_SECP384R1_MLKEM1024_MLKEM_PUBLIC_KEY_BYTES)
#define HMLXKEM_SECP384R1_MLKEM1024_SECRET_KEY_BYTES         (HMLXKEM_SECP384R1_MLKEM1024_EC_PRIVATE_KEY_BYTES + HMLXKEM_SECP384R1_MLKEM1024_MLKEM_SECRET_KEY_BYTES)
#define HMLXKEM_SECP384R1_MLKEM1024_CIPHERTEXT_BYTES         (HMLXKEM_SECP384R1_MLKEM1024_EC_PUBLIC_KEY_BYTES + HMLXKEM_SECP384R1_MLKEM1024_MLKEM_CIPHERTEXT_BYTES)
#define HMLXKEM_SECP384R1_MLKEM1024_SHARED_SECRET_BYTES      (48 + 32)
#define HMLXKEM_SECP384R1_MLKEM1024_MLKEM_KEYPAIR_COINS_BYTES 64
#define HMLXKEM_SECP384R1_MLKEM1024_MLKEM_ENCAPS_COINS_BYTES  32

/* MLKEM1024X448（旧名X448MLKEM1024）：1568字节ML-KEM-1024公钥 || 56字节X448公钥 */
#define HMLXKEM_X448_MLKEM1024_EC_PUBLIC_KEY_BYTES      56
#define HMLXKEM_X448_MLKEM1024_EC_PRIVATE_KEY_BYTES     56
#define HMLXKEM_X448_MLKEM1024_MLKEM_PUBLIC_KEY_BYTES   1568
#define HMLXKEM_X448_MLKEM1024_MLKEM_SECRET_KEY_BYTES   3168
#define HMLXKEM_X448_MLKEM1024_MLKEM_CIPHERTEXT_BYTES   1568
#define HMLXKEM_X448_MLKEM1024_PUBLIC_KEY_BYTES         (HMLXKEM_X448_MLKEM1024_MLKEM_PUBLIC_KEY_BYTES + HMLXKEM_X448_MLKEM1024_EC_PUBLIC_KEY_BYTES)
#define HMLXKEM_X448_MLKEM1024_SECRET_KEY_BYTES         (HMLXKEM_X448_MLKEM1024_MLKEM_SECRET_KEY_BYTES + HMLXKEM_X448_MLKEM1024_EC_PRIVATE_KEY_BYTES)
#define HMLXKEM_X448_MLKEM1024_CIPHERTEXT_BYTES         (HMLXKEM_X448_MLKEM1024_MLKEM_CIPHERTEXT_BYTES + HMLXKEM_X448_MLKEM1024_EC_PUBLIC_KEY_BYTES)
#define HMLXKEM_X448_MLKEM1024_SHARED_SECRET_BYTES      (32 + 56)
#define HMLXKEM_X448_MLKEM1024_MLKEM_KEYPAIR_COINS_BYTES 64
#define HMLXKEM_X448_MLKEM1024_MLKEM_ENCAPS_COINS_BYTES  32

/* MLKEM1024X448主名称常量别名 */
#define HMLXKEM_MLKEM1024_X448_EC_PUBLIC_KEY_BYTES       HMLXKEM_X448_MLKEM1024_EC_PUBLIC_KEY_BYTES
#define HMLXKEM_MLKEM1024_X448_EC_PRIVATE_KEY_BYTES      HMLXKEM_X448_MLKEM1024_EC_PRIVATE_KEY_BYTES
#define HMLXKEM_MLKEM1024_X448_MLKEM_PUBLIC_KEY_BYTES    HMLXKEM_X448_MLKEM1024_MLKEM_PUBLIC_KEY_BYTES
#define HMLXKEM_MLKEM1024_X448_MLKEM_SECRET_KEY_BYTES    HMLXKEM_X448_MLKEM1024_MLKEM_SECRET_KEY_BYTES
#define HMLXKEM_MLKEM1024_X448_MLKEM_CIPHERTEXT_BYTES    HMLXKEM_X448_MLKEM1024_MLKEM_CIPHERTEXT_BYTES
#define HMLXKEM_MLKEM1024_X448_PUBLIC_KEY_BYTES         HMLXKEM_X448_MLKEM1024_PUBLIC_KEY_BYTES
#define HMLXKEM_MLKEM1024_X448_SECRET_KEY_BYTES         HMLXKEM_X448_MLKEM1024_SECRET_KEY_BYTES
#define HMLXKEM_MLKEM1024_X448_CIPHERTEXT_BYTES         HMLXKEM_X448_MLKEM1024_CIPHERTEXT_BYTES
#define HMLXKEM_MLKEM1024_X448_SHARED_SECRET_BYTES      HMLXKEM_X448_MLKEM1024_SHARED_SECRET_BYTES
#define HMLXKEM_MLKEM1024_X448_MLKEM_KEYPAIR_COINS_BYTES HMLXKEM_X448_MLKEM1024_MLKEM_KEYPAIR_COINS_BYTES
#define HMLXKEM_MLKEM1024_X448_MLKEM_ENCAPS_COINS_BYTES  HMLXKEM_X448_MLKEM1024_MLKEM_ENCAPS_COINS_BYTES

/* X25519MLKEM768：1184字节ML-KEM-768公钥 || 32字节X25519公钥 */
#define HMLXKEM_X25519_MLKEM768_EC_PUBLIC_KEY_BYTES      32
#define HMLXKEM_X25519_MLKEM768_EC_PRIVATE_KEY_BYTES     32
#define HMLXKEM_X25519_MLKEM768_MLKEM_PUBLIC_KEY_BYTES   1184
#define HMLXKEM_X25519_MLKEM768_MLKEM_SECRET_KEY_BYTES   2400
#define HMLXKEM_X25519_MLKEM768_MLKEM_CIPHERTEXT_BYTES   1088
#define HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES         (HMLXKEM_X25519_MLKEM768_MLKEM_PUBLIC_KEY_BYTES + HMLXKEM_X25519_MLKEM768_EC_PUBLIC_KEY_BYTES)
#define HMLXKEM_X25519_MLKEM768_SECRET_KEY_BYTES         (HMLXKEM_X25519_MLKEM768_MLKEM_SECRET_KEY_BYTES + HMLXKEM_X25519_MLKEM768_EC_PRIVATE_KEY_BYTES)
#define HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES         (HMLXKEM_X25519_MLKEM768_MLKEM_CIPHERTEXT_BYTES + HMLXKEM_X25519_MLKEM768_EC_PUBLIC_KEY_BYTES)
#define HMLXKEM_X25519_MLKEM768_SHARED_SECRET_BYTES      (32 + 32)
#define HMLXKEM_X25519_MLKEM768_MLKEM_KEYPAIR_COINS_BYTES 64
#define HMLXKEM_X25519_MLKEM768_MLKEM_ENCAPS_COINS_BYTES  32

/* MLKEM512X25519：800字节ML-KEM-512公钥 || 32字节X25519公钥 */
#define HMLXKEM_MLKEM512_X25519_EC_PUBLIC_KEY_BYTES      32
#define HMLXKEM_MLKEM512_X25519_EC_PRIVATE_KEY_BYTES     32
#define HMLXKEM_MLKEM512_X25519_MLKEM_PUBLIC_KEY_BYTES   800
#define HMLXKEM_MLKEM512_X25519_MLKEM_SECRET_KEY_BYTES   1632
#define HMLXKEM_MLKEM512_X25519_MLKEM_CIPHERTEXT_BYTES   768
#define HMLXKEM_MLKEM512_X25519_PUBLIC_KEY_BYTES         (HMLXKEM_MLKEM512_X25519_MLKEM_PUBLIC_KEY_BYTES + HMLXKEM_MLKEM512_X25519_EC_PUBLIC_KEY_BYTES)
#define HMLXKEM_MLKEM512_X25519_SECRET_KEY_BYTES         (HMLXKEM_MLKEM512_X25519_MLKEM_SECRET_KEY_BYTES + HMLXKEM_MLKEM512_X25519_EC_PRIVATE_KEY_BYTES)
#define HMLXKEM_MLKEM512_X25519_CIPHERTEXT_BYTES         (HMLXKEM_MLKEM512_X25519_MLKEM_CIPHERTEXT_BYTES + HMLXKEM_MLKEM512_X25519_EC_PUBLIC_KEY_BYTES)
#define HMLXKEM_MLKEM512_X25519_SHARED_SECRET_BYTES      (32 + 32)
#define HMLXKEM_MLKEM512_X25519_MLKEM_KEYPAIR_COINS_BYTES 64
#define HMLXKEM_MLKEM512_X25519_MLKEM_ENCAPS_COINS_BYTES  32

/* curveSM2MLKEM768：65字节SEC1公钥 || 1184字节ML-KEM-768公钥 */
#define HMLXKEM_CURVESM2_MLKEM768_EC_PUBLIC_KEY_BYTES      65
#define HMLXKEM_CURVESM2_MLKEM768_EC_PRIVATE_KEY_BYTES     32
#define HMLXKEM_CURVESM2_MLKEM768_MLKEM_PUBLIC_KEY_BYTES   1184
#define HMLXKEM_CURVESM2_MLKEM768_MLKEM_SECRET_KEY_BYTES   2400
#define HMLXKEM_CURVESM2_MLKEM768_MLKEM_CIPHERTEXT_BYTES   1088
#define HMLXKEM_CURVESM2_MLKEM768_PUBLIC_KEY_BYTES         (HMLXKEM_CURVESM2_MLKEM768_EC_PUBLIC_KEY_BYTES + HMLXKEM_CURVESM2_MLKEM768_MLKEM_PUBLIC_KEY_BYTES)
#define HMLXKEM_CURVESM2_MLKEM768_SECRET_KEY_BYTES         (HMLXKEM_CURVESM2_MLKEM768_EC_PRIVATE_KEY_BYTES + HMLXKEM_CURVESM2_MLKEM768_MLKEM_SECRET_KEY_BYTES)
#define HMLXKEM_CURVESM2_MLKEM768_CIPHERTEXT_BYTES         (HMLXKEM_CURVESM2_MLKEM768_EC_PUBLIC_KEY_BYTES + HMLXKEM_CURVESM2_MLKEM768_MLKEM_CIPHERTEXT_BYTES)
#define HMLXKEM_CURVESM2_MLKEM768_SHARED_SECRET_BYTES      (32 + 32)
#define HMLXKEM_CURVESM2_MLKEM768_MLKEM_KEYPAIR_COINS_BYTES 64
#define HMLXKEM_CURVESM2_MLKEM768_MLKEM_ENCAPS_COINS_BYTES  32

/** \brief 获取算法主名称
 *
 * MLKEM1024X448为主名称，旧名称X448MLKEM1024仅由hmlxkem_algorithm_from_name接受。
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \return const char* 算法主名称，算法无效时返回NULL
 */
const char *hmlxkem_algorithm_name(hmlxkem_algorithm_t algorithm);

/** \brief 从名称解析算法
 *
 * 名称区分大小写，必须完整匹配主名称；MLKEM1024X448同时接受旧别名X448MLKEM1024。
 * 非法参数或未知名称返回false且不修改输出。
 *
 * \param name const char* 算法名称
 * \param algorithm hmlxkem_algorithm_t* 算法输出
 * \return bool 是否成功
 */
bool hmlxkem_algorithm_from_name(const char *name,hmlxkem_algorithm_t *algorithm);

/** \brief 获取公钥长度
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \return size_t 公钥长度，算法无效时返回0
 */
size_t hmlxkem_public_key_size(hmlxkem_algorithm_t algorithm);

/** \brief 获取私钥长度
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \return size_t 私钥长度，算法无效时返回0
 */
size_t hmlxkem_secret_key_size(hmlxkem_algorithm_t algorithm);

/** \brief 获取密文长度
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \return size_t 密文长度，算法无效时返回0
 */
size_t hmlxkem_ciphertext_size(hmlxkem_algorithm_t algorithm);

/** \brief 获取共享密钥长度
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \return size_t 共享密钥长度，算法无效时返回0
 */
size_t hmlxkem_shared_secret_size(hmlxkem_algorithm_t algorithm);

/** \brief 获取ML-KEM密钥生成随机种子长度
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \return size_t 种子长度，算法无效时返回0
 */
size_t hmlxkem_mlkem_keypair_coins_size(hmlxkem_algorithm_t algorithm);

/** \brief 获取EC私钥长度
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \return size_t 私钥长度，算法无效时返回0
 */
size_t hmlxkem_ec_private_key_size(hmlxkem_algorithm_t algorithm);

/** \brief 生成混合KEM密钥对
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \param public_key uint8_t* 公钥(hmlxkem_public_key_size)
 * \param secret_key uint8_t* 私钥(hmlxkem_secret_key_size)
 * \return bool 是否成功
 */
bool hmlxkem_keypair(hmlxkem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key);

/** \brief 确定性生成混合KEM密钥对
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param mlkem_coins const uint8_t* ML-KEM种子d||z(hmlxkem_mlkem_keypair_coins_size)
 * \param ec_private_key const uint8_t* EC私钥(hmlxkem_ec_private_key_size)
 * \return bool 是否成功
 */
bool hmlxkem_keypair_derand(hmlxkem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *mlkem_coins,const uint8_t *ec_private_key);

/** \brief 混合KEM封装
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \param ciphertext uint8_t* 密文(hmlxkem_ciphertext_size)
 * \param shared_secret uint8_t* 共享密钥(hmlxkem_shared_secret_size)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否成功
 */
bool hmlxkem_encaps(hmlxkem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key);

/** \brief 确定性混合KEM封装
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \param ciphertext uint8_t* 密文
 * \param shared_secret uint8_t* 共享密钥
 * \param public_key const uint8_t* 公钥
 * \param mlkem_coins const uint8_t* ML-KEM封装种子m(HMLXKEM_*_MLKEM_ENCAPS_COINS_BYTES)
 * \param ec_private_key const uint8_t* EC临时私钥(hmlxkem_ec_private_key_size)
 * \return bool 是否成功
 */
bool hmlxkem_encaps_derand(hmlxkem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *mlkem_coins,const uint8_t *ec_private_key);

/** \brief 混合KEM解封装
 *
 * 注意：ML-KEM密文被篡改时按FIPS 203隐式拒绝，返回成功但共享密钥不同。
 *
 * \param algorithm hmlxkem_algorithm_t 算法
 * \param shared_secret uint8_t* 共享密钥
 * \param ciphertext const uint8_t* 密文
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功
 */
bool hmlxkem_decaps(hmlxkem_algorithm_t algorithm,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key);

#ifdef __cplusplus
}
#endif

#endif // __HMLXKEM_H__
