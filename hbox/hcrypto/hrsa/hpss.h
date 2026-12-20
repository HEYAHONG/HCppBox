/***************************************************************
 * Name:      hpss.h
 * Purpose:   声明hpss接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPSS_H__
#define __HPSS_H__
#include "../../hdefaults.h"
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "hrsa1024.h"
#include "hrsa2048.h"
#include "hrsa3072.h"
#include "hrsa4096.h"
#include "hrsa_key.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HPSS_MAX_KEY_BYTES      (HRSA_KEY_MAX_BYTES)
#define HPSS_MAX_HASH_BYTES     (64)
#define HPSS_MAX_SALT_BYTES     (HPSS_MAX_KEY_BYTES)

/*
 * RSA公钥/私钥策略边界。可在编译时覆盖：
 * - 模数真实位长必须在[HRSA_RSA_MIN_MODULUS_BITS, HRSA_RSA_MAX_MODULUS_BITS]内；
 * - 公钥指数规范化后必须非零、>=3且为奇数,且位长不超过HRSA_RSA_MAX_EXPONENT_BITS。
 * 默认边界兼容现有512~8192位测试向量并阻止超大模数/指数放大模幂计算。
 */
#ifndef HRSA_RSA_MIN_MODULUS_BITS
#define HRSA_RSA_MIN_MODULUS_BITS       (512)
#endif
#ifndef HRSA_RSA_MAX_MODULUS_BITS
#define HRSA_RSA_MAX_MODULUS_BITS       (16384)
#endif
#ifndef HRSA_RSA_MAX_EXPONENT_BITS
#define HRSA_RSA_MAX_EXPONENT_BITS      (256)
#endif

/** \brief 获取RSA模数策略最小位长 */
size_t hpss_rsa_min_modulus_bits(void);

/** \brief 获取RSA模数策略最大位长 */
size_t hpss_rsa_max_modulus_bits(void);

/** \brief 获取RSA公钥指数策略最大位长 */
size_t hpss_rsa_max_exponent_bits(void);

/** \brief 校验RSA模数策略
 *
 * 忽略前导0x00后计算真实位长,要求非空、非全零且位长在策略范围内。
 * 成功时输出规范化字节长度与真实模数位长(均可选)。
 */
bool hpss_rsa_modulus_policy_check(const uint8_t *n,size_t n_length,size_t *normalized_length,size_t *modulus_bits);

/** \brief 校验RSA公钥指数策略
 *
 * 忽略前导0x00后要求有效长度非零且不超过模数字节数;数值必须>=3且为奇数,
 * 位长不超过策略上限。
 */
bool hpss_rsa_public_exponent_policy_check(const uint8_t *e,size_t e_length,size_t modulus_bytes);

typedef union
{
    hrsa1024_context_t  rsa1024;
    hrsa2048_context_t  rsa2048;
    hrsa3072_context_t  rsa3072;
    hrsa4096_context_t  rsa4096;
}   hpss_rsa_context_t;

typedef struct
{
    hpss_rsa_context_t  rsa;
    uint8_t             em[HPSS_MAX_KEY_BYTES];
    uint8_t             db[HPSS_MAX_KEY_BYTES];
    uint8_t             h[HPSS_MAX_HASH_BYTES];
    uint8_t             mhash[HPSS_MAX_HASH_BYTES];
}   hpss_context_t;

typedef enum
{
    HPSS_HASH_SHA1      = 1,
    HPSS_HASH_SHA224    = 2,
    HPSS_HASH_SHA256    = 3,
    HPSS_HASH_SHA384    = 4,
    HPSS_HASH_SHA512    = 5
}   hpss_hash_algorithm_t;

/** \brief 获取摘要长度
 *
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \return size_t 摘要长度(0表示不支持)
 *
 */
size_t hpss_hash_length(hpss_hash_algorithm_t hash);

/*
 * 固定容量RSA密钥。各字段长度不得超过HPSS_MAX_KEY_BYTES；字段允许前导0x00,
 * 按跳过前导零后的有效值字节长度校验不超过模数字节数,全零非空字段拒绝。
 */
typedef hrsa_key_t hpss_key_t;

/** \brief 获取密钥模数位数
 *
 * \param key const hpss_key_t* 密钥
 * \return size_t 密钥模数位数(0表示不支持)
 *
 */
size_t hpss_key_bits(const hpss_key_t *key);

/** \brief EMSA-PSS编码
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param mhash const uint8_t* 消息摘要
 * \param mhash_length size_t 消息摘要长度
 * \param em_bits size_t 编码位数
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param em uint8_t* 编码输出
 * \param em_length size_t 编码输出长度
 * \return bool 是否成功
 *
 */
bool hpss_emsa_pss_encode(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length);

/** \brief EMSA-PSS编码(可指定MGF1摘要)
 */
bool hpss_emsa_pss_encode_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length);

/** \brief EMSA-PSS验证
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param mhash const uint8_t* 消息摘要
 * \param mhash_length size_t 消息摘要长度
 * \param em_bits size_t 编码位数
 * \param em const uint8_t* 编码
 * \param em_length size_t 编码长度
 * \return bool 是否验证通过
 *
 */
bool hpss_emsa_pss_verify(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length);

/** \brief EMSA-PSS验证(可指定MGF1摘要)
 */
bool hpss_emsa_pss_verify_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length);

/** \brief RSA-PSS签名(随机盐)
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param key const hpss_key_t* 私钥(需要n与d,n/d长度不超过HPSS_MAX_KEY_BYTES)
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度(输入为signature缓冲区容量,至少为密钥模数字节数;容量不足时返回false并置0)
 * \return bool 是否成功
 *
 */
bool hpss_sign(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,uint8_t *signature,size_t *signature_length);

/** \brief RSA-PSS签名(指定盐)
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param key const hpss_key_t* 私钥(需要n与d,n/d长度不超过HPSS_MAX_KEY_BYTES)
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度(输入为signature缓冲区容量,至少为密钥模数字节数;容量不足时返回false并置0)
 * \return bool 是否成功
 *
 */
bool hpss_sign_with_salt(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length);

/** \brief RSA-PSS签名(指定盐与MGF1摘要)
 *
 * 参数语义与hpss_sign_with_salt一致,signature_length输入为signature缓冲区容量。
 */
bool hpss_sign_with_salt_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length);

/** \brief RSA-PSS验签
 *
 * \param ctx hpss_context_t* 上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param key const hpss_key_t* 公钥(需要n与e)
 * \param signature const uint8_t* 签名
 * \param signature_length size_t 签名长度
 * \return bool 是否验证通过
 *
 */
bool hpss_verify(hpss_context_t *ctx,hpss_hash_algorithm_t hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length);

/** \brief RSA-PSS验签(可指定MGF1摘要)
 */
bool hpss_verify_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length);

/** \brief RSA-PSS验签(校验盐长度并指定MGF1摘要)
 *
 * \param salt_length size_t 签名参数中要求的盐长度
 */
bool hpss_verify_with_salt_length_ex(hpss_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_key_t *key,const uint8_t *signature,size_t signature_length,size_t salt_length);

/*
 * 动态RSA-PSS接口。
 *
 * 与固定容量的hpss_*接口不同,动态接口不做512字节密钥限制,上下文按
 * 模数字节数(key_bytes=ceil(modBits/8))在调用方缓冲区中初始化,支持
 * 策略范围内的任意长度模数与签名(受HRSA_RSA_MAX_MODULUS_BITS边界约束)。
 * 模数按大端传入,其前导0在计算位数时被忽略:
 * - hpss_dynamic_key_bits返回规范化后的字节长度*8;
 * - hpss_dynamic_modulus_bits返回模数真实位长modBits;
 * RSA-PSS按RFC 8017使用emBits=modBits-1、emLen=ceil(emBits/8),当
 * emLen<key_bytes时签名左侧补零到key_bytes,验签要求恢复数据的多余
 * 前导字节均为0。
 */
typedef struct
{
    const uint8_t *n;               /**< 模数,大端模式 */
    size_t         n_length;
    const uint8_t *e;               /**< 公钥指数,大端模式 */
    size_t         e_length;
    const uint8_t *d;               /**< 私钥指数,大端模式 */
    size_t         d_length;
    const uint8_t *p;               /**< CRT p,大端模式 */
    size_t         p_length;
    const uint8_t *q;               /**< CRT q,大端模式 */
    size_t         q_length;
    const uint8_t *dp;              /**< CRT dp,大端模式 */
    size_t         dp_length;
    const uint8_t *dq;              /**< CRT dq,大端模式 */
    size_t         dq_length;
    const uint8_t *qinv;            /**< CRT qinv,大端模式 */
    size_t         qinv_length;
}   hpss_dynamic_key_t;
/* 动态密钥各字段允许前导0x00,按有效值字节长度校验不超过key_bytes;全零非空字段拒绝。 */

typedef struct hpss_dynamic_context hpss_dynamic_context_t;

/** \brief 获取动态RSA密钥模数字节容量对应位数
 *
 * 忽略n的前导0后按实际字节长度计算bits=key_bytes*8,与
 * hpss_dynamic_modulus_bits返回的真实模数位长不同。
 *
 * \param key const hpss_dynamic_key_t* 密钥
 * \return size_t 字节长度*8(0表示无效)
 */
size_t hpss_dynamic_key_bits(const hpss_dynamic_key_t *key);

/** \brief 获取动态RSA密钥模数真实位长
 *
 * 忽略n的前导0后按首字节最高有效位计算modBits(如2047位模数返回2047),
 * 用于RFC 8017 RSA-PSS的emBits=modBits-1与emLen=ceil(emBits/8)。
 * NULL、空模数、全零模数或长度溢出时返回0。
 *
 * \param key const hpss_dynamic_key_t* 密钥
 * \return size_t 模数真实位长(0表示无效)
 */
size_t hpss_dynamic_modulus_bits(const hpss_dynamic_key_t *key);

/** \brief 获取动态hpss上下文所需缓冲区大小
 *
 * \param key_bytes size_t 模数字节数(去除前导0后的模数长度)
 * \return size_t 所需字节数(包含内部RSA/CRT/PSS临时空间,无额外堆分配),失败返回0
 */
size_t hpss_dynamic_context_size(size_t key_bytes);

/** \brief 获取动态hpss上下文缓冲区对齐 */
size_t hpss_dynamic_context_alignment(void);

/** \brief 在用户缓冲区中初始化动态hpss上下文
 *
 * \param buffer void* 用户缓冲区,需满足hpss_dynamic_context_alignment()对齐
 * \param buffer_size size_t 缓冲区大小
 * \param key_bytes size_t 模数字节数
 * \return hpss_dynamic_context_t* 成功返回上下文,失败返回NULL
 */
hpss_dynamic_context_t *hpss_dynamic_context_init(void *buffer,size_t buffer_size,size_t key_bytes);

/** \brief 反初始化动态hpss上下文并清零敏感数据 */
void hpss_dynamic_context_deinit(hpss_dynamic_context_t *ctx);

/** \brief 创建动态hpss上下文(内部堆分配) */
hpss_dynamic_context_t *hpss_dynamic_context_create(size_t key_bytes);

/** \brief 释放动态hpss上下文 */
void hpss_dynamic_context_destroy(hpss_dynamic_context_t *ctx);

/** \brief 动态EMSA-PSS编码
 *
 * 语义与hpss_emsa_pss_encode_ex一致,支持ctx容量范围内的任意em长度。
 * em_bits为RFC 8017的emBits(通常为modBits-1),em_length必须等于
 * ceil(em_bits/8)且不超过ctx的key_bytes。RSA签名/验签接口按真实modBits
 * 自动计算emBits/emLen并处理emLen<key_bytes时的前导零。
 *
 * \param ctx hpss_dynamic_context_t* 动态上下文
 * \param hash hpss_hash_algorithm_t 摘要算法
 * \param mgf1_hash hpss_hash_algorithm_t MGF1摘要算法
 * \param mhash const uint8_t* 消息摘要
 * \param mhash_length size_t 消息摘要长度
 * \param em_bits size_t 编码位数
 * \param salt const uint8_t* 盐
 * \param salt_length size_t 盐长度
 * \param em uint8_t* 编码输出
 * \param em_length size_t 编码输出长度
 * \return bool 是否成功
 */
bool hpss_dynamic_emsa_pss_encode(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *salt,size_t salt_length,uint8_t *em,size_t em_length);

/** \brief 动态EMSA-PSS验证
 *
 * 语义与hpss_emsa_pss_verify_ex一致。
 */
bool hpss_dynamic_emsa_pss_verify(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length);

/** \brief 动态EMSA-PSS验证(校验盐长度)
 *
 * 除要求编码合法外,还要求编码中的盐长度等于salt_length。
 */
bool hpss_dynamic_emsa_pss_verify_with_salt_length(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *mhash,size_t mhash_length,size_t em_bits,const uint8_t *em,size_t em_length,size_t salt_length);

/** \brief 动态RSA-PSS签名(指定盐与MGF1摘要)
 *
 * 参数语义与hpss_sign_with_salt_ex一致。key需提供n及d(或完整CRT字段p/q/dp/dq/qinv)。
 * 各字段允许前导0x00,按跳过前导零后的有效字节长度校验不超过key_bytes;全零字段拒绝。
 * signature_length输入为signature缓冲区容量,至少为模数字节数;容量不足时返回false并置0。
 */
bool hpss_dynamic_sign_with_salt_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length);

/** \brief 动态RSA-PSS签名(随机盐)
 *
 * 随机盐长度等于hash_length,其余语义与hpss_dynamic_sign_with_salt_ex一致。
 */
bool hpss_dynamic_sign_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,uint8_t *signature,size_t *signature_length);

/** \brief 动态RSA-PSS验签(指定MGF1摘要)
 *
 * 参数语义与hpss_verify_ex一致,signature_length必须等于模数字节数。
 * 各公钥字段允许前导0x00(按有效值校验);验签按真实modBits计算emLen并校验
 * RSA恢复数据左侧多余前导字节必须为0。
 */
bool hpss_dynamic_verify_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *signature,size_t signature_length);

/** \brief 动态RSA-PSS验签(校验盐长度并指定MGF1摘要)
 *
 * 参数语义与hpss_verify_with_salt_length_ex一致,signature_length必须等于模数字节数。
 */
bool hpss_dynamic_verify_with_salt_length_ex(hpss_dynamic_context_t *ctx,hpss_hash_algorithm_t hash,hpss_hash_algorithm_t mgf1_hash,const uint8_t *message,size_t message_length,const hpss_dynamic_key_t *key,const uint8_t *signature,size_t signature_length,size_t salt_length);


/** \brief 获取hpss上下文所需缓冲区大小 */
size_t hpss_context_size(void);

/** \brief 获取hpss上下文所需缓冲区对齐 */
size_t hpss_context_alignment(void);

/** \brief 在用户缓冲区中初始化hpss上下文
 *
 * \param buffer void* 用户缓冲区，需满足hpss_context_alignment()对齐
 * \param buffer_size size_t 缓冲区大小
 * \return hpss_context_t* 成功返回上下文，失败返回NULL
 */
hpss_context_t *hpss_context_init(void *buffer,size_t buffer_size);

/** \brief 反初始化hpss上下文 */
void hpss_context_deinit(hpss_context_t *ctx);

/** \brief 创建hpss上下文 */
hpss_context_t *hpss_context_create(void);

/** \brief 释放hpss上下文 */
void hpss_context_destroy(hpss_context_t *ctx);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPSS_H__
