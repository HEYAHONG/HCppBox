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
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "../hbignum.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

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

typedef struct hrsa_crt_context hrsa_crt_context_t;
struct hrsa_crt_context
{
    hrsa_crt_key_t key;
    huint4128_t state[4];
    huint4128_t scratch[16];
};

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


/** \brief 获取RSA CRT上下文所需缓冲区大小 */
size_t hrsa_crt_context_size(void);

/** \brief 获取RSA CRT上下文所需缓冲区对齐 */
size_t hrsa_crt_context_alignment(void);

/** \brief 在用户缓冲区中初始化RSA CRT上下文 */
hrsa_crt_context_t *hrsa_crt_context_init(void *buffer,size_t buffer_size);

/** \brief 反初始化RSA CRT上下文 */
void hrsa_crt_context_deinit(hrsa_crt_context_t *ctx);

/** \brief 创建RSA CRT上下文 */
hrsa_crt_context_t *hrsa_crt_context_create(void);

/** \brief 释放RSA CRT上下文 */
void hrsa_crt_context_destroy(hrsa_crt_context_t *ctx);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HRSA_KEYGEN_H__
