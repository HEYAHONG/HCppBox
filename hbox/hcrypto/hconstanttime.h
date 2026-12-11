/***************************************************************
 * Name:      hconstanttime.h
 * Purpose:   声明常量时间比较接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCONSTANTTIME_H__
#define __HCONSTANTTIME_H__
#include "stddef.h"
#include "stdint.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 常量时间内存比较
 *
 * \param left const void* 左侧缓冲区
 * \param right const void* 右侧缓冲区
 * \param length size_t 比较长度
 * \return int 0表示相同,非0表示不同
 *
 */
static inline int hconstant_time_memcmp(const void *left,const void *right,size_t length)
{
    const uint8_t *left_bytes=(const uint8_t *)left;
    const uint8_t *right_bytes=(const uint8_t *)right;
    uint8_t difference=0;
    for(size_t i=0; i<length; i++)
    {
        difference|=(uint8_t)(left_bytes[i]^right_bytes[i]);
    }
    return difference!=0;
}

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HCONSTANTTIME_H__
