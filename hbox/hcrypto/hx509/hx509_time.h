/***************************************************************
 * Name:      hx509_time.h
 * Purpose:   声明hx509时间辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_TIME_H__
#define __HX509_TIME_H__
#include "stdint.h"
#include "string.h"
#include "../../hdefaults.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

static inline int64_t hx509_time_now(void)
{
    hgettimeofday_timeval_t now;
    memset(&now,0,sizeof(now));
    if(hgettimeofday(&now,NULL)==0)
    {
        return (int64_t)now.tv_sec;
    }
    return 0;
}

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_TIME_H__
