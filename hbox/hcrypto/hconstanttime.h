/***************************************************************
 * Name:      hconstanttime.h
 * Purpose:   声明常量时间比较接口与可配置开关
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCONSTANTTIME_H__
#define __HCONSTANTTIME_H__
#include "../hdefaults.h"
#include "stddef.h"
#include "stdint.h"

/*
 * 常量时间/侧信道加固编译期开关(可外部通过-D覆盖)。
 *
 * HCRYPTO_CONSTANT_TIME为总开关,默认1;各算法开关默认跟随总开关,也可单独覆盖。
 * 启用时:秘密标量乘/秘密模运算走统一执行路径(固定迭代次数、无秘密分支与秘密索引、
 * 分支无关掩码选择),临时敏感数据在成功与失败路径清零。
 * 禁用(0)时回退原有可变时间兼容/性能路径,功能结果不变。
 * 所有实现均为纯可移植C,不依赖平台专用指令。
 */
#ifndef HCRYPTO_CONSTANT_TIME
#define HCRYPTO_CONSTANT_TIME 1
#endif

#ifndef HECDSA_CONSTANT_TIME
#define HECDSA_CONSTANT_TIME HCRYPTO_CONSTANT_TIME
#endif

#ifndef HECDSA_BIN_CONSTANT_TIME
#define HECDSA_BIN_CONSTANT_TIME HECDSA_CONSTANT_TIME
#endif

#ifndef HSM2_CONSTANT_TIME
#define HSM2_CONSTANT_TIME HCRYPTO_CONSTANT_TIME
#endif

#ifndef HEDDSA_CONSTANT_TIME
#define HEDDSA_CONSTANT_TIME HCRYPTO_CONSTANT_TIME
#endif

#ifndef HGOST_CONSTANT_TIME
#define HGOST_CONSTANT_TIME HCRYPTO_CONSTANT_TIME
#endif

/*
 * 内部测试接口开关:仅单元测试构建启用,用于统计常量时间路径实际执行次数,
 * 防止宏被忽略或静默失效。默认关闭,不进入公共符号表。
 */
#ifndef HCRYPTO_ENABLE_INTERNAL_TEST_API
#define HCRYPTO_ENABLE_INTERNAL_TEST_API 0
#endif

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

/** \brief 阻止编译器依据取值优化常量时间掩码
 *
 * \param value uint64_t 输入值
 * \return uint64_t 与输入相同的值
 *
 */
static inline uint64_t hconstant_time_value_barrier_u64(uint64_t value)
{
    volatile uint64_t barrier=value;
    return barrier;
}

/** \brief 将条件(最低位)转换为全1/全0掩码
 *
 * \param condition uint64_t 条件值
 * \return uint64_t 最低位为1时返回UINT64_MAX,否则返回0
 *
 */
static inline uint64_t hconstant_time_mask_u64(uint64_t condition)
{
    return (uint64_t)0-hconstant_time_value_barrier_u64(condition&1u);
}

/** \brief 常量时间判断64位数是否为0
 *
 * \param value uint64_t 输入值
 * \return uint64_t 为0返回1,否则返回0
 *
 */
static inline uint64_t hconstant_time_is_zero_u64(uint64_t value)
{
    uint64_t nonzero=(value|((~value)+1u))>>63;
    return nonzero^1u;
}

/** \brief 常量时间判断64位数是否相等
 *
 * \param left uint64_t 左侧值
 * \param right uint64_t 右侧值
 * \return uint64_t 相等返回1,否则返回0
 *
 */
static inline uint64_t hconstant_time_equal_u64(uint64_t left,uint64_t right)
{
    return hconstant_time_is_zero_u64(left^right);
}

/** \brief 常量时间选择64位数
 *
 * \param mask uint64_t 全1/全0掩码
 * \param if_true uint64_t 掩码为全1时的返回值
 * \param if_false uint64_t 掩码为全0时的返回值
 * \return uint64_t 选择结果
 *
 */
static inline uint64_t hconstant_time_select_u64(uint64_t mask,uint64_t if_true,uint64_t if_false)
{
    return (if_true&mask)|(if_false&(~mask));
}

/** \brief 常量时间条件交换64位数
 *
 * \param left uint64_t* 左侧数
 * \param right uint64_t* 右侧数
 * \param condition uint64_t 条件(最低位为1时交换)
 *
 */
static inline void hconstant_time_cswap_u64(uint64_t *left,uint64_t *right,uint64_t condition)
{
    uint64_t mask=hconstant_time_mask_u64(condition);
    uint64_t difference=(*left^*right)&mask;
    *left^=difference;
    *right^=difference;
}

#if HCRYPTO_ENABLE_INTERNAL_TEST_API
#define HCRYPTO_CONSTANT_TIME_TEST_FLAG_HCRYPTO     (1u<<0)
#define HCRYPTO_CONSTANT_TIME_TEST_FLAG_HECDSA      (1u<<1)
#define HCRYPTO_CONSTANT_TIME_TEST_FLAG_HECDSA_BIN  (1u<<2)
#define HCRYPTO_CONSTANT_TIME_TEST_FLAG_HSM2        (1u<<3)
#define HCRYPTO_CONSTANT_TIME_TEST_FLAG_HEDDSA      (1u<<4)
#define HCRYPTO_CONSTANT_TIME_TEST_FLAG_HGOST       (1u<<5)

typedef struct hcrypto_constant_time_test_state
{
    uint32_t enabled_flags;
    uint64_t scalar_mul_count;
    uint64_t modmul_count;
    uint64_t modinv_count;
} hcrypto_constant_time_test_state_t;

void hcrypto_constant_time_test_get_state(hcrypto_constant_time_test_state_t *state);
void hcrypto_constant_time_test_reset_counts(void);
#endif // HCRYPTO_ENABLE_INTERNAL_TEST_API

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HCONSTANTTIME_H__
