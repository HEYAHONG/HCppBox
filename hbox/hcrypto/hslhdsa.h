/***************************************************************
 * Name:      hslhdsa.h
 * Purpose:   声明SLH-DSA(FIPS 205)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * SLH-DSA实现参考FIPS 205。
 **************************************************************/
#ifndef __HSLHDSA_H__
#define __HSLHDSA_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES   32
#define HSLHDSA_SHA2_128S_SECRET_KEY_BYTES   64
#define HSLHDSA_SHA2_128S_SEED_BYTES         48
#define HSLHDSA_SHA2_128S_SIGNATURE_BYTES    7856
#define HSLHDSA_SHA2_128S_RANDOMIZER_BYTES   16
#define HSLHDSA_MAX_CONTEXT_BYTES            255

#define HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES   32
#define HSLHDSA_SHA2_128F_SECRET_KEY_BYTES   64
#define HSLHDSA_SHA2_128F_SEED_BYTES         48
#define HSLHDSA_SHA2_128F_SIGNATURE_BYTES    17088
#define HSLHDSA_SHA2_128F_RANDOMIZER_BYTES   16

#define HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES   48
#define HSLHDSA_SHA2_192S_SECRET_KEY_BYTES   96
#define HSLHDSA_SHA2_192S_SEED_BYTES         72
#define HSLHDSA_SHA2_192S_SIGNATURE_BYTES    16224
#define HSLHDSA_SHA2_192S_RANDOMIZER_BYTES   24

#define HSLHDSA_SHA2_192F_PUBLIC_KEY_BYTES   48
#define HSLHDSA_SHA2_192F_SECRET_KEY_BYTES   96
#define HSLHDSA_SHA2_192F_SEED_BYTES         72
#define HSLHDSA_SHA2_192F_SIGNATURE_BYTES    35664
#define HSLHDSA_SHA2_192F_RANDOMIZER_BYTES   24

#define HSLHDSA_SHA2_256S_PUBLIC_KEY_BYTES   64
#define HSLHDSA_SHA2_256S_SECRET_KEY_BYTES   128
#define HSLHDSA_SHA2_256S_SEED_BYTES         96
#define HSLHDSA_SHA2_256S_SIGNATURE_BYTES    29792
#define HSLHDSA_SHA2_256S_RANDOMIZER_BYTES   32

#define HSLHDSA_SHA2_256F_PUBLIC_KEY_BYTES   64
#define HSLHDSA_SHA2_256F_SECRET_KEY_BYTES   128
#define HSLHDSA_SHA2_256F_SEED_BYTES         96
#define HSLHDSA_SHA2_256F_SIGNATURE_BYTES    49856
#define HSLHDSA_SHA2_256F_RANDOMIZER_BYTES   32

#define HSLHDSA_SHAKE_128S_PUBLIC_KEY_BYTES   32
#define HSLHDSA_SHAKE_128S_SECRET_KEY_BYTES   64
#define HSLHDSA_SHAKE_128S_SEED_BYTES         48
#define HSLHDSA_SHAKE_128S_SIGNATURE_BYTES    7856
#define HSLHDSA_SHAKE_128S_RANDOMIZER_BYTES   16

#define HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES   32
#define HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES   64
#define HSLHDSA_SHAKE_128F_SEED_BYTES         48
#define HSLHDSA_SHAKE_128F_SIGNATURE_BYTES    17088
#define HSLHDSA_SHAKE_128F_RANDOMIZER_BYTES   16

#define HSLHDSA_SHAKE_192S_PUBLIC_KEY_BYTES   48
#define HSLHDSA_SHAKE_192S_SECRET_KEY_BYTES   96
#define HSLHDSA_SHAKE_192S_SEED_BYTES         72
#define HSLHDSA_SHAKE_192S_SIGNATURE_BYTES    16224
#define HSLHDSA_SHAKE_192S_RANDOMIZER_BYTES   24

#define HSLHDSA_SHAKE_192F_PUBLIC_KEY_BYTES   48
#define HSLHDSA_SHAKE_192F_SECRET_KEY_BYTES   96
#define HSLHDSA_SHAKE_192F_SEED_BYTES         72
#define HSLHDSA_SHAKE_192F_SIGNATURE_BYTES    35664
#define HSLHDSA_SHAKE_192F_RANDOMIZER_BYTES   24

#define HSLHDSA_SHAKE_256S_PUBLIC_KEY_BYTES   64
#define HSLHDSA_SHAKE_256S_SECRET_KEY_BYTES   128
#define HSLHDSA_SHAKE_256S_SEED_BYTES         96
#define HSLHDSA_SHAKE_256S_SIGNATURE_BYTES    29792
#define HSLHDSA_SHAKE_256S_RANDOMIZER_BYTES   32

#define HSLHDSA_SHAKE_256F_PUBLIC_KEY_BYTES   64
#define HSLHDSA_SHAKE_256F_SECRET_KEY_BYTES   128
#define HSLHDSA_SHAKE_256F_SEED_BYTES         96
#define HSLHDSA_SHAKE_256F_SIGNATURE_BYTES    49856
#define HSLHDSA_SHAKE_256F_RANDOMIZER_BYTES   32

/** \brief SHA2-128S生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHA2_128S_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128s_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHA2-128S确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHA2_128S_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128s_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHA2-128S随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_128S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128s_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHA2-128S确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_128S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128s_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-128S验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_128s_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHA2-128S随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_128S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128s_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHA2-128S确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_128S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128s_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-128S验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_128s_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHA2-128F生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHA2_128F_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128f_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHA2-128F确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHA2_128F_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128f_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHA2-128F随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_128F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128f_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHA2-128F确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_128F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128f_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-128F验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_128f_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHA2-128F随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_128F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128f_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHA2-128F确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_128F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_128f_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-128F验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_128f_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHA2-192S生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHA2_192S_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192s_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHA2-192S确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHA2_192S_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192s_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHA2-192S随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_192S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192s_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHA2-192S确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_192S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192s_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-192S验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_192s_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHA2-192S随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_192S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192s_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHA2-192S确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_192S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192s_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-192S验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_192s_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHA2-192F生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHA2_192F_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHA2_192F_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192f_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHA2-192F确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHA2_192F_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192f_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHA2-192F随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_192F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192f_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHA2-192F确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_192F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192f_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-192F验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_192f_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHA2-192F随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_192F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192f_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHA2-192F确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_192F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_192f_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-192F验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_192f_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHA2-256S生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHA2_256S_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHA2_256S_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256s_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHA2-256S确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHA2_256S_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256s_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHA2-256S随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_256S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256s_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHA2-256S确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_256S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256s_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-256S验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_256s_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHA2-256S随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_256S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256s_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHA2-256S确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_256S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256s_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-256S验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_256s_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHA2-256F生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHA2_256F_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHA2_256F_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256f_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHA2-256F确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHA2_256F_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256f_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHA2-256F随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_256F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256f_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHA2-256F确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_256F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256f_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-256F验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_256f_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHA2-256F随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHA2_256F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256f_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHA2-256F确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHA2_256F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_sha2_256f_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHA2-256F验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_sha2_256f_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHAKE-128S生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHAKE_128S_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHAKE_128S_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128s_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHAKE-128S确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHAKE_128S_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128s_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHAKE-128S随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_128S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128s_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHAKE-128S确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_128S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128s_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-128S验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_128s_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHAKE-128S随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_128S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128s_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHAKE-128S确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_128S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128s_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-128S验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_128s_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHAKE-128F生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128f_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHAKE-128F确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHAKE_128F_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128f_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHAKE-128F随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_128F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128f_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHAKE-128F确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_128F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128f_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-128F验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_128f_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHAKE-128F随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_128F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128f_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHAKE-128F确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_128F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_128f_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-128F验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_128f_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHAKE-192S生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHAKE_192S_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHAKE_192S_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192s_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHAKE-192S确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHAKE_192S_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192s_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHAKE-192S随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_192S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192s_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHAKE-192S确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_192S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192s_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-192S验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_192s_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHAKE-192S随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_192S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192s_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHAKE-192S确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_192S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192s_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-192S验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_192s_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHAKE-192F生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHAKE_192F_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHAKE_192F_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192f_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHAKE-192F确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHAKE_192F_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192f_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHAKE-192F随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_192F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192f_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHAKE-192F确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_192F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192f_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-192F验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_192f_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHAKE-192F随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_192F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192f_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHAKE-192F确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_192F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_192f_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-192F验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_192f_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHAKE-256S生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHAKE_256S_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHAKE_256S_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256s_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHAKE-256S确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHAKE_256S_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256s_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHAKE-256S随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_256S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256s_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHAKE-256S确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_256S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256s_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-256S验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_256s_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHAKE-256S随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_256S_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256s_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHAKE-256S确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_256S_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256s_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-256S验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_256s_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

/** \brief SHAKE-256F生成密钥对
 *
 * \param public_key uint8_t* 公钥(HSLHDSA_SHAKE_256F_PUBLIC_KEY_BYTES)
 * \param secret_key uint8_t* 私钥(HSLHDSA_SHAKE_256F_SECRET_KEY_BYTES)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256f_keypair(uint8_t *public_key,uint8_t *secret_key);

/** \brief SHAKE-256F确定性生成密钥对
 *
 * \param public_key uint8_t* 公钥
 * \param secret_key uint8_t* 私钥
 * \param seed const uint8_t* 种子(HSLHDSA_SHAKE_256F_SEED_BYTES),由SK.seed||SK.prf||PK.seed组成
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256f_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed);

/** \brief SHAKE-256F随机化签名(空上下文)
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_256F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256f_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key);

/** \brief SHAKE-256F确定性签名(空上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_256F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256f_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-256F验签(空上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_256f_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key);

/** \brief SHAKE-256F随机化签名(指定上下文)
 *
 * 消息编码为M' = 0x00 || len(context) || context || message。
 *
 * \param signature uint8_t* 签名(HSLHDSA_SHAKE_256F_SIGNATURE_BYTES)
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256f_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key);

/** \brief SHAKE-256F确定性签名(指定上下文)
 *
 * \param signature uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param secret_key const uint8_t* 私钥
 * \param opt_rand const uint8_t* 随机数(HSLHDSA_SHAKE_256F_RANDOMIZER_BYTES),传入PK.seed时等价FIPS 205确定性签名
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hslhdsa_shake_256f_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand);

/** \brief SHAKE-256F验签(指定上下文)
 *
 * \param signature const uint8_t* 签名
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param context const uint8_t* 上下文(可为NULL)
 * \param context_length size_t 上下文长度(不超过HSLHDSA_MAX_CONTEXT_BYTES)
 * \param public_key const uint8_t* 公钥
 * \return bool 是否通过
 */
bool hslhdsa_shake_256f_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key);

#ifdef __cplusplus
}
#endif

#endif // __HSLHDSA_H__
