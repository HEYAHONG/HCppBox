/***************************************************************
 * Name:      hmlkem.h
 * Purpose:   声明ML-KEM(FIPS 203)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-07
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * ML-KEM-768实现派生自PQClean(CC0/公有领域)与CRYSTALS-Kyber参考实现。
 **************************************************************/
#ifndef __HMLKEM_H__
#define __HMLKEM_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HMLKEM512_PUBLIC_KEY_BYTES  800
#define HMLKEM512_SECRET_KEY_BYTES  1632
#define HMLKEM512_CIPHERTEXT_BYTES  768
#define HMLKEM512_SHARED_SECRET_BYTES 32
#define HMLKEM512_KEYPAIR_COINS_BYTES 64
#define HMLKEM512_ENCAPS_COINS_BYTES  32

#define HMLKEM768_PUBLIC_KEY_BYTES  1184
#define HMLKEM768_SECRET_KEY_BYTES  2400
#define HMLKEM768_CIPHERTEXT_BYTES  1088
#define HMLKEM768_SHARED_SECRET_BYTES 32
#define HMLKEM768_KEYPAIR_COINS_BYTES 64
#define HMLKEM768_ENCAPS_COINS_BYTES  32

#define HMLKEM1024_PUBLIC_KEY_BYTES  1568
#define HMLKEM1024_SECRET_KEY_BYTES  3168
#define HMLKEM1024_CIPHERTEXT_BYTES  1568
#define HMLKEM1024_SHARED_SECRET_BYTES 32
#define HMLKEM1024_KEYPAIR_COINS_BYTES 64
#define HMLKEM1024_ENCAPS_COINS_BYTES  32

/** \brief ML-KEM-512生成密钥对
 *
 * \param public_key uint8_t* 公钥(HMLKEM512_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HMLKEM512_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem512_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief ML-KEM-512确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param coins const uint8_t* 随机种子d||z(HMLKEM512_KEYPAIR_COINS_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem512_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins);

/** \brief ML-KEM-512封装公钥合法性检查(FIPS 203 7.2 modulus check)
 *
 * \param public_key const uint8_t* 公钥
 * \return bool 长度/模数检查是否通过
 */
bool hmlkem512_check_encapsulation_key(const uint8_t *public_key);

/** \brief ML-KEM-512封装
 *
 * \param ciphertext uint8_t* 密文(HMLKEM512_CIPHERTEXT_BYTES)
 * \param shared_secret uint8_t* 共享密钥(HMLKEM512_SHARED_SECRET_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem512_encaps(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key);

/** \brief ML-KEM-512确定性封装
 *
 * \param ciphertext uint8_t* 密文
 * \param shared_secret uint8_t* 共享密钥
 * \param public_key const uint8_t* 公钥
 * \param coins const uint8_t* 随机种子m(HMLKEM512_ENCAPS_COINS_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem512_encaps_derand(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins);

/** \brief ML-KEM-512解封装
 *
 * 注意：密文被篡改时按FIPS 203隐式拒绝，返回值为成功但共享密钥不同。
 *
 * \param shared_secret uint8_t* 共享密钥
 * \param ciphertext const uint8_t* 密文
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem512_decaps(uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key);

/** \brief ML-KEM-768生成密钥对
 *
 * \param public_key uint8_t* 公钥(HMLKEM768_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HMLKEM768_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem768_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief ML-KEM-768确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param coins const uint8_t* 随机种子d||z(HMLKEM768_KEYPAIR_COINS_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem768_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins);

/** \brief ML-KEM-768封装公钥合法性检查(FIPS 203 7.2 modulus check)
 *
 * \param public_key const uint8_t* 公钥
 * \return bool 长度/模数检查是否通过
 */
bool hmlkem768_check_encapsulation_key(const uint8_t *public_key);

/** \brief ML-KEM-768封装
 *
 * \param ciphertext uint8_t* 密文(HMLKEM768_CIPHERTEXT_BYTES)
 * \param shared_secret uint8_t* 共享密钥(HMLKEM768_SHARED_SECRET_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem768_encaps(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key);

/** \brief ML-KEM-768确定性封装
 *
 * \param ciphertext uint8_t* 密文
 * \param shared_secret uint8_t* 共享密钥
 * \param public_key const uint8_t* 公钥
 * \param coins const uint8_t* 随机种子m(HMLKEM768_ENCAPS_COINS_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem768_encaps_derand(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins);

/** \brief ML-KEM-768解封装
 *
 * 注意：密文被篡改时按FIPS 203隐式拒绝，返回值为成功但共享密钥不同。
 *
 * \param shared_secret uint8_t* 共享密钥
 * \param ciphertext const uint8_t* 密文
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem768_decaps(uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key);

/** \brief ML-KEM-1024生成密钥对
 *
 * \param public_key uint8_t* 公钥(HMLKEM1024_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HMLKEM1024_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem1024_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief ML-KEM-1024确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param coins const uint8_t* 随机种子d||z(HMLKEM1024_KEYPAIR_COINS_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem1024_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins);

/** \brief ML-KEM-1024封装公钥合法性检查(FIPS 203 7.2 modulus check)
 *
 * \param public_key const uint8_t* 公钥
 * \return bool 长度/模数检查是否通过
 */
bool hmlkem1024_check_encapsulation_key(const uint8_t *public_key);

/** \brief ML-KEM-1024封装
 *
 * \param ciphertext uint8_t* 密文(HMLKEM1024_CIPHERTEXT_BYTES)
 * \param shared_secret uint8_t* 共享密钥(HMLKEM1024_SHARED_SECRET_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem1024_encaps(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key);

/** \brief ML-KEM-1024确定性封装
 *
 * \param ciphertext uint8_t* 密文
 * \param shared_secret uint8_t* 共享密钥
 * \param public_key const uint8_t* 公钥
 * \param coins const uint8_t* 随机种子m(HMLKEM1024_ENCAPS_COINS_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem1024_encaps_derand(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins);

/** \brief ML-KEM-1024解封装
 *
 * 注意：密文被篡改时按FIPS 203隐式拒绝，返回值为成功但共享密钥不同。
 *
 * \param shared_secret uint8_t* 共享密钥
 * \param ciphertext const uint8_t* 密文
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmlkem1024_decaps(uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key);

#ifdef __cplusplus
}
#endif

#endif // __HMLKEM_H__
