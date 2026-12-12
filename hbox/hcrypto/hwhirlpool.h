/***************************************************************
 * Name:      hwhirlpool.h
 * Purpose:   声明hwhirlpool接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HWHIRLPOOL_H__
#define __HWHIRLPOOL_H__
#include "stdint.h"
#include "stdbool.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * Whirlpool（ISO 10118-3）
 */
typedef uint8_t hwhirlpool_whirlpool_t[64];

/*
 * Whirlpool 消息块
 */
typedef uint8_t hwhirlpool_message_block_t[64];

/*
 * Whirlpool上下文
 */
typedef struct hwhirlpool_context hwhirlpool_context_t;
struct hwhirlpool_context
{
    uint8_t state[64];
    hwhirlpool_message_block_t buffer;
    uint64_t bits[4];
    size_t index;
};

/** \brief whirlpool 开始
 *
 * \param ctx hwhirlpool_context_t* whirlpool上下文指针
 * \return int 0=未出错
 *
 */
int hwhirlpool_starts(hwhirlpool_context_t *ctx);

/** \brief whirlpool 更新
 *
 * \param ctx hwhirlpool_context_t* whirlpool上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hwhirlpool_update(hwhirlpool_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief whirlpool 完成
 *
 * \param ctx hwhirlpool_context_t* whirlpool上下文指针
 * \param output hwhirlpool_whirlpool_t 输出Whirlpool
 * \return int 0=未出错
 *
 */
int hwhirlpool_finish(hwhirlpool_context_t *ctx,hwhirlpool_whirlpool_t output);

/** \brief whirlpool计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t    输入数据长度
 * \param output hwhirlpool_whirlpool_t 输出Whirlpool
 * \return int 0=未出错
 *
 */
int hwhirlpool(const uint8_t *input,size_t ilen,hwhirlpool_whirlpool_t output);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HWHIRLPOOL_H__
