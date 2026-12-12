/***************************************************************
 * Name:      hkt.h
 * Purpose:   声明hkt接口（KangarooTwelve，RFC 9861）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HKT_H__
#define __HKT_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "hkeccak.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HKT_CHUNK_SIZE              8192
#define HKT_MAX_CUSTOMIZATION       8192
#define HKT128_BLOCK_SIZE           168
#define HKT256_BLOCK_SIZE           136

/*
 * KangarooTwelve上下文
 */
typedef struct hkt_context hkt_context_t;
struct hkt_context
{
    hkeccak_sponge_t root;
    hkeccak_sponge_t leaf;
    uint8_t custom[HKT_MAX_CUSTOMIZATION];
    size_t custom_length;
    size_t chunk_length;
    size_t cv_count;
    unsigned int bitlen;
    bool tree_started;
    bool finalized;
};

/** \brief KT128 开始
 *
 * \param ctx hkt_context_t* KT上下文指针
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度（不大于HKT_MAX_CUSTOMIZATION）
 * \return int 0=未出错
 *
 */
int hkt128_starts(hkt_context_t *ctx,const uint8_t *custom,size_t custom_length);

/** \brief KT128 更新
 *
 * \param ctx hkt_context_t* KT上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hkt128_update(hkt_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief KT128 完成
 *
 * \param ctx hkt_context_t* KT上下文指针
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkt128_finish(hkt_context_t *ctx,uint8_t *output,size_t olen);

/** \brief KT128计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度（不大于HKT_MAX_CUSTOMIZATION）
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkt128(const uint8_t *input,size_t ilen,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t olen);

/** \brief KT256 开始
 *
 * \param ctx hkt_context_t* KT上下文指针
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度（不大于HKT_MAX_CUSTOMIZATION）
 * \return int 0=未出错
 *
 */
int hkt256_starts(hkt_context_t *ctx,const uint8_t *custom,size_t custom_length);

/** \brief KT256 更新
 *
 * \param ctx hkt_context_t* KT上下文指针
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \return int 0=未出错
 *
 */
int hkt256_update(hkt_context_t *ctx,const uint8_t *input,size_t ilen);

/** \brief KT256 完成
 *
 * \param ctx hkt_context_t* KT上下文指针
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkt256_finish(hkt_context_t *ctx,uint8_t *output,size_t olen);

/** \brief KT256计算
 *
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入数据长度
 * \param custom const uint8_t* 自定义字符串，custom_length为0时可为NULL
 * \param custom_length size_t 自定义字符串长度（不大于HKT_MAX_CUSTOMIZATION）
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkt256(const uint8_t *input,size_t ilen,const uint8_t *custom,size_t custom_length,uint8_t *output,size_t olen);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HKT_H__
