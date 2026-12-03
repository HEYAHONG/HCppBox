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

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HRSA_KEYGEN_H__
