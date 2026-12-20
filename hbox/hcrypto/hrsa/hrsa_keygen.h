/***************************************************************
 * Name:      hrsa_keygen.h
 * Purpose:   声明RSA密钥生成上下文
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HRSA_KEYGEN_H__
#define __HRSA_KEYGEN_H__
#include "../../hdefaults.h"
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "../hbignum.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * RSA私钥运算盲化开关(编译期可外部覆盖)。
 * - 默认1:启用盲化。非CRT私钥运算使用随机基盲化(随机r、r^{-1}与r^d参与运算后去除盲化),
 *   CRT私钥运算使用两个随机因子对p/q分量指数盲化(dp+kp*(p-1)、dq+kq*(q-1))。
 *   随机源为hgetrandom,随机失败或无法获得合法盲化因子时返回失败并清零敏感临时数据,
 *   不回退到未盲化运算。
 * - 0:禁用盲化,保留未盲化的兼容/性能回退路径。
 * 可通过-DHRSA_BLINDING=0在编译时关闭。
 */
#ifndef HRSA_BLINDING
#define HRSA_BLINDING 1
#endif

#ifndef HRSA_KEYGEN_CONTEXT_TEMP_COUNT
#define HRSA_KEYGEN_CONTEXT_TEMP_COUNT 16
#endif // HRSA_KEYGEN_CONTEXT_TEMP_COUNT

/*
 * RSA CRT运算上下文,缓存CRT运算所需的临时大数。
 */
#define HRSA_CRT_MAX_BYTES          (4128/8)

typedef struct
{
    uint8_t n[HRSA_CRT_MAX_BYTES];
    size_t n_length;
    uint8_t e[HRSA_CRT_MAX_BYTES];
    size_t e_length;
    uint8_t d[HRSA_CRT_MAX_BYTES];
    size_t d_length;
    uint8_t p[HRSA_CRT_MAX_BYTES];
    size_t p_length;
    uint8_t q[HRSA_CRT_MAX_BYTES];
    size_t q_length;
    uint8_t dp[HRSA_CRT_MAX_BYTES];
    size_t dp_length;
    uint8_t dq[HRSA_CRT_MAX_BYTES];
    size_t dq_length;
    uint8_t qinv[HRSA_CRT_MAX_BYTES];
    size_t qinv_length;
}   hrsa_crt_bytes_t;

typedef struct
{
    uint8_t p[HRSA_CRT_MAX_BYTES];
    size_t p_length;
    uint8_t q[HRSA_CRT_MAX_BYTES];
    size_t q_length;
    uint8_t dp[HRSA_CRT_MAX_BYTES];
    size_t dp_length;
    uint8_t dq[HRSA_CRT_MAX_BYTES];
    size_t dq_length;
    uint8_t qinv[HRSA_CRT_MAX_BYTES];
    size_t qinv_length;
}   hrsa_crt_key_t;

/*
 * RSA CRT运算上下文,按RSA模数位数动态分配临时大数容量。
 * 实际布局由hrsa_keygen.c定义,调用方应使用hrsa_crt_context_size(_for_bits)
 * 与hrsa_crt_context_init(_for_bits)在用户缓冲区中初始化。
 */
typedef struct hrsa_crt_context hrsa_crt_context_t;

typedef struct hrsa1024_keygen_context hrsa1024_keygen_context_t;
struct hrsa1024_keygen_context
{
    huint1056_t n;
    huint1056_t e;
    huint1056_t d;
    huint1056_t p;
    huint1056_t q;
    huint1056_t dp;
    huint1056_t dq;
    huint1056_t qinv;
    huint1056_t tmp[HRSA_KEYGEN_CONTEXT_TEMP_COUNT];
};

typedef struct hrsa2048_keygen_context hrsa2048_keygen_context_t;
struct hrsa2048_keygen_context
{
    huint2080_t n;
    huint2080_t e;
    huint2080_t d;
    huint2080_t p;
    huint2080_t q;
    huint2080_t dp;
    huint2080_t dq;
    huint2080_t qinv;
    huint2080_t tmp[HRSA_KEYGEN_CONTEXT_TEMP_COUNT];
};

typedef struct hrsa3072_keygen_context hrsa3072_keygen_context_t;
struct hrsa3072_keygen_context
{
    huint3104_t n;
    huint3104_t e;
    huint3104_t d;
    huint3104_t p;
    huint3104_t q;
    huint3104_t dp;
    huint3104_t dq;
    huint3104_t qinv;
    huint3104_t tmp[HRSA_KEYGEN_CONTEXT_TEMP_COUNT];
};

typedef struct hrsa4096_keygen_context hrsa4096_keygen_context_t;
struct hrsa4096_keygen_context
{
    huint4128_t n;
    huint4128_t e;
    huint4128_t d;
    huint4128_t p;
    huint4128_t q;
    huint4128_t dp;
    huint4128_t dq;
    huint4128_t qinv;
    huint4128_t tmp[HRSA_KEYGEN_CONTEXT_TEMP_COUNT];
};


/** \brief 获取默认（4096位RSA）CRT上下文所需缓冲区大小 */
size_t hrsa_crt_context_size(void);

/** \brief 获取RSA CRT上下文所需缓冲区对齐 */
size_t hrsa_crt_context_alignment(void);

/** \brief 在用户缓冲区中初始化默认（4096位RSA）CRT上下文 */
hrsa_crt_context_t *hrsa_crt_context_init(void *buffer,size_t buffer_size);

/** \brief 反初始化RSA CRT上下文并清零敏感数据 */
void hrsa_crt_context_deinit(hrsa_crt_context_t *ctx);

/** \brief 创建默认（4096位RSA）CRT上下文 */
hrsa_crt_context_t *hrsa_crt_context_create(void);

/** \brief 释放RSA CRT上下文 */
void hrsa_crt_context_destroy(hrsa_crt_context_t *ctx);

/** \brief 获取指定模数位数RSA CRT上下文所需缓冲区大小
 *
 * bits为RSA模数位数,上下文内大数按huintdynamic_size(bits)容量规则分配。
 * 位数非法或大小计算溢出时返回0。
 *
 * \param bits size_t RSA模数位数
 * \return size_t 所需字节数,失败返回0
 */
size_t hrsa_crt_context_size_for_bits(size_t bits);

/** \brief 在用户缓冲区中初始化指定模数位数RSA CRT上下文
 *
 * 校验buffer非NULL、按要求对齐、buffer_size不小于
 * hrsa_crt_context_size_for_bits(bits)且bits合法。
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits size_t RSA模数位数
 * \return hrsa_crt_context_t* 成功返回上下文指针,失败返回NULL
 */
hrsa_crt_context_t *hrsa_crt_context_init_for_bits(void *buffer,size_t buffer_size,size_t bits);

/** \brief 创建指定模数位数RSA CRT上下文（内部堆分配） */
hrsa_crt_context_t *hrsa_crt_context_create_for_bits(size_t bits);

/** \brief 获取RSA CRT上下文的最大模数位数
 *
 * 上下文有效时返回初始化时指定的模数位数,否则返回0。
 *
 * \param ctx const hrsa_crt_context_t* CRT上下文
 * \return size_t 模数位数,上下文无效返回0
 */
size_t hrsa_crt_context_bits(const hrsa_crt_context_t *ctx);

/** \brief 通用RSA CRT私钥运算
 *
 * 使用上下文中的动态大数完成message mod p/q、power_mod、差值、
 * 乘法取模及合并,结果按大端保存到output（语义与huintdynamic_store_be一致）。
 * 参数为空、长度非法/超过上下文密钥字节容量、上下文位数不足或上下文无效时返回false。
 *
 * \param ctx hrsa_crt_context_t* CRT上下文
 * \param p const uint8_t* 素数p（大端）
 * \param p_length size_t p长度
 * \param q const uint8_t* 素数q（大端）
 * \param q_length size_t q长度
 * \param dp const uint8_t* d mod (p-1)（大端）
 * \param dp_length size_t dp长度
 * \param dq const uint8_t* d mod (q-1)（大端）
 * \param dq_length size_t dq长度
 * \param qinv const uint8_t* q在模p下的逆元（大端）
 * \param qinv_length size_t qinv长度
 * \param input const uint8_t* 输入数据块（大端）
 * \param input_length size_t 输入长度
 * \param output uint8_t* 输出密文（大端）
 * \param output_length size_t 输出长度
 * \return bool 是否成功
 */
bool hrsa_crt_encipher(hrsa_crt_context_t *ctx,
    const uint8_t *p,size_t p_length,
    const uint8_t *q,size_t q_length,
    const uint8_t *dp,size_t dp_length,
    const uint8_t *dq,size_t dq_length,
    const uint8_t *qinv,size_t qinv_length,
    const uint8_t *input,size_t input_length,
    uint8_t *output,size_t output_length);

/** \brief 通用RSA CRT私钥运算（动态大数操作数）
 *
 * 与hrsa_crt_encipher完成相同的CRT私钥运算,但p、q、dp、dq、qinv直接以
 * huintdynamic_t提供,无需将操作数序列化到额外字节缓冲区。运算使用上下文中的
 * 动态大数临时块,不进行堆分配,不修改操作数。
 * 要求上下文有效；各操作数非NULL、非0、容量不超过上下文大数块容量且实际位长不超过
 * 上下文密钥位数；input/output非NULL且长度在1..上下文密钥字节数之间。
 * 结果按大端保存到output（语义与huintdynamic_store_be一致）。参数非法时返回false
 * 且不修改output。
 *
 * \param ctx hrsa_crt_context_t* CRT上下文
 * \param p const huintdynamic_t* 素数p
 * \param q const huintdynamic_t* 素数q
 * \param dp const huintdynamic_t* d mod (p-1)
 * \param dq const huintdynamic_t* d mod (q-1)
 * \param qinv const huintdynamic_t* q在模p下的逆元
 * \param input const uint8_t* 输入数据块（大端）
 * \param input_length size_t 输入长度
 * \param output uint8_t* 输出密文（大端）
 * \param output_length size_t 输出长度
 * \return bool 是否成功
 */
bool hrsa_crt_encipher_huintdynamic(hrsa_crt_context_t *ctx,
    const huintdynamic_t *p,const huintdynamic_t *q,
    const huintdynamic_t *dp,const huintdynamic_t *dq,const huintdynamic_t *qinv,
    const uint8_t *input,size_t input_length,
    uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HRSA_KEYGEN_H__
