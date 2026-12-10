/***************************************************************
 * Name:      hsecurezero.h
 * Purpose:   声明安全清零接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-11
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSECUREZERO_H__
#define __HSECUREZERO_H__
#include "stddef.h"
#include "stdint.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

static inline void hsecure_zero(void *buffer,size_t length)
{
    volatile uint8_t *current=(volatile uint8_t *)buffer;
    while(length>0)
    {
        *current=0;
        current++;
        length--;
    }
}

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HSECUREZERO_H__
