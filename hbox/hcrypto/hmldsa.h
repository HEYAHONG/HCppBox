/***************************************************************
 * Name:      hmldsa.h
 * Purpose:   声明ML-DSA(FIPS 204)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * ML-DSA实现参考FIPS 204与Dilithium参考实现(公有领域)。
 **************************************************************/
#ifndef __HMLDSA_H__
#define __HMLDSA_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HMLDSA_SEED_BYTES           32
#define HMLDSA_RANDOMIZER_BYTES     32
#define HMLDSA_MU_BYTES             64
#define HMLDSA_MAX_CONTEXT_BYTES    255

/** \brief HashML-DSA预哈希算法(FIPS 204 Algorithm 4/5)
 *
 * 枚举值为NIST hashAlgs OID末级弧值。
 */
typedef enum
{
    HMLDSA_HASH_SHA256          = 1,
    HMLDSA_HASH_SHA384          = 2,
    HMLDSA_HASH_SHA512          = 3,
    HMLDSA_HASH_SHA224          = 4,
    HMLDSA_HASH_SHA512_224      = 5,
    HMLDSA_HASH_SHA512_256      = 6,
    HMLDSA_HASH_SHA3_224        = 7,
    HMLDSA_HASH_SHA3_256        = 8,
    HMLDSA_HASH_SHA3_384        = 9,
    HMLDSA_HASH_SHA3_512        = 10,
    HMLDSA_HASH_SHAKE128        = 11,
    HMLDSA_HASH_SHAKE256        = 12
} hmldsa_hash_algorithm_t;

#define HMLDSA44_PUBLIC_KEY_BYTES   1312
#define HMLDSA44_SECRET_KEY_BYTES   2560
#define HMLDSA44_SIGNATURE_BYTES    2420

#define HMLDSA65_PUBLIC_KEY_BYTES   1952
#define HMLDSA65_SECRET_KEY_BYTES   4032
#define HMLDSA65_SIGNATURE_BYTES    3309

#define HMLDSA87_PUBLIC_KEY_BYTES   2592
#define HMLDSA87_SECRET_KEY_BYTES   4896
#define HMLDSA87_SIGNATURE_BYTES    4627

/** \brief ML-DSA-44生成密钥对
 *
 * \param public_key uint8_t* 公钥(HMLDSA44_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HMLDSA44_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief ML-DSA-44确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 随机种子(HMLDSA_SEED_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief ML-DSA-44签名(随机化,空上下文)
 *
 * \param signature uint8_t* 签名(HMLDSA44_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief ML-DSA-44确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES),全0时等价FIPS 204确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-44签名(随机化,指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief ML-DSA-44确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-44验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa44_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief ML-DSA-44验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa44_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief ML-DSA-44 HashML-DSA预哈希签名(随机化)
 *
 * M' = 0x01 || len(ctx) || ctx || DER(OID) || PH(M),签名编码与ML-DSA相同。
 *
 * \param signature uint8_t* 签名(HMLDSA44_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param hash_algorithm hmldsa_hash_algorithm_t 预哈希算法
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_prehash_sign(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief ML-DSA-44 HashML-DSA预哈希确定性签名
 *
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_prehash_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-44 HashML-DSA预哈希验签
 *
 * \return bool 是否通过
 */
bool hmldsa44_prehash_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief ML-DSA-44计算外部mu值(pure模式)
 *
 * mu = SHAKE256(tr || 0x00 || len(ctx) || ctx || message,64),其中tr = SHAKE256(public_key,64)。
 *
 * \param public_key const uint8_t* 公钥
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param mu uint8_t* mu值(HMLDSA_MU_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_mu(const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,uint8_t *mu);

/** \brief ML-DSA-44使用外部mu值签名(随机化)
 *
 * \param signature uint8_t* 签名(HMLDSA44_SIGNATURE_BYTES)
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_sign_mu(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key);

/** \brief ML-DSA-44使用外部mu值确定性签名
 *
 * \param signature uint8_t* 签名
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_sign_mu_derand(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-44使用外部mu值验签
 *
 * \param signature const uint8_t* 签名
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa44_verify_mu(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key);

/** \brief 由ML-DSA-44私钥导出公钥
 *
 * \param public_key uint8_t* 公钥(HMLDSA44_PUBLIC_KEY_BYTES)
 * \param secret_key const uint8_t* 私钥(HMLDSA44_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa44_public_key_from_secret(uint8_t *public_key,const uint8_t *secret_key);

/** \brief ML-DSA-65生成密钥对
 *
 * \param public_key uint8_t* 公钥(HMLDSA65_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HMLDSA65_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief ML-DSA-65确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 随机种子(HMLDSA_SEED_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief ML-DSA-65签名(随机化,空上下文)
 *
 * \param signature uint8_t* 签名(HMLDSA65_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief ML-DSA-65确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-65签名(随机化,指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief ML-DSA-65确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-65验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa65_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief ML-DSA-65验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa65_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief ML-DSA-65 HashML-DSA预哈希签名(随机化)
 */
bool hmldsa65_prehash_sign(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief ML-DSA-65 HashML-DSA预哈希确定性签名
 */
bool hmldsa65_prehash_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-65 HashML-DSA预哈希验签
 */
bool hmldsa65_prehash_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief ML-DSA-65计算外部mu值(pure模式)
 *
 * mu = SHAKE256(tr || 0x00 || len(ctx) || ctx || message,64),其中tr = SHAKE256(public_key,64)。
 *
 * \param public_key const uint8_t* 公钥
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param mu uint8_t* mu值(HMLDSA_MU_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_mu(const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,uint8_t *mu);

/** \brief ML-DSA-65使用外部mu值签名(随机化)
 *
 * \param signature uint8_t* 签名(HMLDSA65_SIGNATURE_BYTES)
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_sign_mu(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key);

/** \brief ML-DSA-65使用外部mu值确定性签名
 *
 * \param signature uint8_t* 签名
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_sign_mu_derand(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-65使用外部mu值验签
 *
 * \param signature const uint8_t* 签名
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa65_verify_mu(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key);

/** \brief 由ML-DSA-65私钥导出公钥
 *
 * \param public_key uint8_t* 公钥(HMLDSA65_PUBLIC_KEY_BYTES)
 * \param secret_key const uint8_t* 私钥(HMLDSA65_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa65_public_key_from_secret(uint8_t *public_key,const uint8_t *secret_key);

/** \brief ML-DSA-87生成密钥对
 *
 * \param public_key uint8_t* 公钥(HMLDSA87_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HMLDSA87_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief ML-DSA-87确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 随机种子(HMLDSA_SEED_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief ML-DSA-87签名(随机化,空上下文)
 *
 * \param signature uint8_t* 签名(HMLDSA87_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief ML-DSA-87确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-87签名(随机化,指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief ML-DSA-87确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-87验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa87_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief ML-DSA-87验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa87_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief ML-DSA-87 HashML-DSA预哈希签名(随机化)
 */
bool hmldsa87_prehash_sign(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief ML-DSA-87 HashML-DSA预哈希确定性签名
 */
bool hmldsa87_prehash_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-87 HashML-DSA预哈希验签
 */
bool hmldsa87_prehash_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief ML-DSA-87计算外部mu值(pure模式)
 *
 * mu = SHAKE256(tr || 0x00 || len(ctx) || ctx || message,64),其中tr = SHAKE256(public_key,64)。
 *
 * \param public_key const uint8_t* 公钥
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HMLDSA_MAX_CONTEXT_BYTES)
 * \param mu uint8_t* mu值(HMLDSA_MU_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_mu(const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,uint8_t *mu);

/** \brief ML-DSA-87使用外部mu值签名(随机化)
 *
 * \param signature uint8_t* 签名(HMLDSA87_SIGNATURE_BYTES)
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_sign_mu(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key);

/** \brief ML-DSA-87使用外部mu值确定性签名
 *
 * \param signature uint8_t* 签名
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param randomizer const uint8_t* 随机数(HMLDSA_RANDOMIZER_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_sign_mu_derand(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer);

/** \brief ML-DSA-87使用外部mu值验签
 *
 * \param signature const uint8_t* 签名
 * \param mu const uint8_t* mu值(HMLDSA_MU_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hmldsa87_verify_mu(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key);

/** \brief 由ML-DSA-87私钥导出公钥
 *
 * \param public_key uint8_t* 公钥(HMLDSA87_PUBLIC_KEY_BYTES)
 * \param secret_key const uint8_t* 私钥(HMLDSA87_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hmldsa87_public_key_from_secret(uint8_t *public_key,const uint8_t *secret_key);

#ifdef __cplusplus
}
#endif

#endif // __HMLDSA_H__
