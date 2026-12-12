/***************************************************************
 * Name:      hmd2.h
 * Purpose:   声明hmd2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HMD2_H__
#define __HMD2_H__
#include "stdint.h"
#include "stdbool.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * MD2
 */
typedef uint8_t hmd2_md2_t[16];

/*
 * MD2 消息块
 */
typedef uint8_t hmd2_message_block_t[16];

/*
 * MD2上下文
 */
typedef struct hmd2_context hmd2_context_t;
struct hmd2_context
{
    uint8_t state[16];
    uint8_t checksum[16];
    hmd2_message_block_t buffer;
    size_t index;
};

/** \brief md2 开始
 *
 * \param ctx hmd2_context_t* md2上下文指针
 * \return int 0=未出错
 *
 */
int hmd2_starts(hmd2_context_t *ctx);

/** \brief md2 更新
 *
 * \param ctx hmd2_context_t* md2上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hmd2_update(hmd2_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief md2 完成
 *
 * \param ctx hmd2_context_t* md2上下文指针
 * \param output hmd2_md2_t 输出MD2
 * \return int 0=未出错
 *
 */
int hmd2_finish(hmd2_context_t *ctx,hmd2_md2_t output);

/** \brief md2计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t    输入数据长度
 * \param output hmd2_md2_t 输出MD2
 * \return int 0=未出错
 *
 */
int hmd2_md2(const uint8_t *input,size_t ilen,hmd2_md2_t output);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HMD2_H__
