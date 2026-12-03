/***************************************************************
 * Name:      hmd5sha1.h
 * Purpose:   声明MD5-SHA1接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HMD5SHA1_H__
#define __HMD5SHA1_H__
#include "stdint.h"
#include "stdbool.h"
#include "string.h"
#include "hmd5.h"
#include "hsha.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HMD5SHA1_SIZE 36

typedef uint8_t hmd5sha1_t[HMD5SHA1_SIZE];

typedef struct hmd5sha1_context hmd5sha1_context_t;
struct hmd5sha1_context
{
    hmd5_context_t md5;
    hsha1_context_t sha1;
};

int hmd5sha1_starts(hmd5sha1_context_t *ctx);
int hmd5sha1_update(hmd5sha1_context_t *ctx,const uint8_t *input,size_t ilen);
int hmd5sha1_finish(hmd5sha1_context_t *ctx,hmd5sha1_t output);
int hmd5sha1(const uint8_t *input,size_t ilen,hmd5sha1_t output);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HMD5SHA1_H__
