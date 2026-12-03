/***************************************************************
 * Name:      hblake2.h
 * Purpose:   声明BLAKE2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HBLAKE2_H__
#define __HBLAKE2_H__
#include "stdint.h"
#include "stdbool.h"
#include "string.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HBLAKE2B_BLOCK_SIZE 128
#define HBLAKE2B_MAX_OUTPUT_SIZE 64
#define HBLAKE2S_BLOCK_SIZE 64
#define HBLAKE2S_MAX_OUTPUT_SIZE 32

typedef uint8_t hblake2b_t[HBLAKE2B_MAX_OUTPUT_SIZE];
typedef uint8_t hblake2s_t[HBLAKE2S_MAX_OUTPUT_SIZE];

typedef struct hblake2b_context hblake2b_context_t;
struct hblake2b_context
{
    uint64_t h[8];
    uint64_t t[2];
    uint8_t buffer[HBLAKE2B_BLOCK_SIZE];
    size_t buffer_length;
    size_t output_length;
};

typedef struct hblake2s_context hblake2s_context_t;
struct hblake2s_context
{
    uint32_t h[8];
    uint32_t t[2];
    uint8_t buffer[HBLAKE2S_BLOCK_SIZE];
    size_t buffer_length;
    size_t output_length;
};

int hblake2b_starts(hblake2b_context_t *ctx,size_t output_length);
int hblake2b_update(hblake2b_context_t *ctx,const uint8_t *input,size_t ilen);
int hblake2b_finish(hblake2b_context_t *ctx,uint8_t *output,size_t output_length);
int hblake2b(const uint8_t *input,size_t ilen,uint8_t *output,size_t output_length);

int hblake2s_starts(hblake2s_context_t *ctx,size_t output_length);
int hblake2s_update(hblake2s_context_t *ctx,const uint8_t *input,size_t ilen);
int hblake2s_finish(hblake2s_context_t *ctx,uint8_t *output,size_t output_length);
int hblake2s(const uint8_t *input,size_t ilen,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HBLAKE2_H__
