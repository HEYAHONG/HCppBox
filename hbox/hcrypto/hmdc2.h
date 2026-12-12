/***************************************************************
 * Name:      hmdc2.h
 * Purpose:   声明hmdc2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HMDC2_H__
#define __HMDC2_H__
#include "stdint.h"
#include "stdbool.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * MDC2（ISO 10118-2，OpenSSL legacy语义）
 */
typedef uint8_t hmdc2_mdc2_t[16];

/*
 * MDC2 消息块
 */
typedef uint8_t hmdc2_message_block_t[8];

/*
 * MDC2上下文
 */
typedef struct hmdc2_context hmdc2_context_t;
struct hmdc2_context
{
    uint8_t h[8];
    uint8_t hh[8];
    hmdc2_message_block_t buffer;
    size_t index;
    unsigned int pad_type;
};

/** \brief mdc2 开始（默认pad_type=1）
 *
 * \param ctx hmdc2_context_t* mdc2上下文指针
 * \return int 0=未出错
 *
 */
int hmdc2_starts(hmdc2_context_t *ctx);

/** \brief mdc2 开始并指定填充类型
 *
 * pad_type为2时使用0x80填充（OpenSSL MDC2语义），其它值按默认方式填充。
 *
 * \param ctx hmdc2_context_t* mdc2上下文指针
 * \param pad_type unsigned int 填充类型
 * \return int 0=未出错
 *
 */
int hmdc2_starts_ex(hmdc2_context_t *ctx,unsigned int pad_type);

/** \brief mdc2 更新
 *
 * \param ctx hmdc2_context_t* mdc2上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hmdc2_update(hmdc2_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief mdc2 完成
 *
 * \param ctx hmdc2_context_t* mdc2上下文指针
 * \param output hmdc2_mdc2_t 输出MDC2
 * \return int 0=未出错
 *
 */
int hmdc2_finish(hmdc2_context_t *ctx,hmdc2_mdc2_t output);

/** \brief mdc2计算（默认pad_type=1）
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t    输入数据长度
 * \param output hmdc2_mdc2_t 输出MDC2
 * \return int 0=未出错
 *
 */
int hmdc2_mdc2(const uint8_t *input,size_t ilen,hmdc2_mdc2_t output);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HMDC2_H__
