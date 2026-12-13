/***************************************************************
 * Name:      huint12288.h
 * Purpose:   声明huint12288接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-23
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HUINT12288_H__
#define __HUINT12288_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HUINT12288_BITS_COUNT 12288

typedef struct huint12288 huint12288_t;
struct huint12288
{
    uint32_t val[(HUINT12288_BITS_COUNT/(sizeof(uint32_t)*8))+((HUINT12288_BITS_COUNT%(sizeof(uint32_t)*8))!=0?1:0)];
};


/** \brief 从字节中加载大数
 *
 * \param num huint12288_t* 大数指针
 * \param bytes const uint8_t* 字节（小端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint12288_load(huint12288_t *num,const uint8_t *bytes,size_t bytes_count);

/** \brief 从字节中加载大数
 *
 * \param num huint12288_t* 大数指针
 * \param bytes const uint8_t* 字节（大端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint12288_load_be(huint12288_t *num,const uint8_t *bytes,size_t bytes_count);


/** \brief 从数字中加载大数
 *
 * \param num huint12288_t* 大数
 * \param uint32_num uint32_t 数字
 *
 */
void huint12288_load_uint32(huint12288_t *num,uint32_t uint32_num);

/** \brief 从数字中加载大数
 *
 * \param num huint12288_t* 大数
 * \param uint64_num uint64_t 数字
 *
 */
void huint12288_load_uint64(huint12288_t *num,uint64_t uint64_num);

/** \brief 保存大数到字节
 *
 * \param num huint12288_t* 大数指针
 * \param bytes uint8_t* 字节（小端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint12288_store(huint12288_t *num,uint8_t *bytes,size_t bytes_count);


/** \brief 保存大数到字节
 *
 * \param num huint12288_t* 大数指针
 * \param bytes uint8_t* 字节（大端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint12288_store_be(huint12288_t *num,uint8_t *bytes,size_t bytes_count);


/** \brief 保存大数数字
 *
 * \param num huint12288_t* 大数
 * \param uint32_num uint32_t* 数字
 *
 */
void huint12288_store_uint32(const huint12288_t *num,uint32_t* uint32_num);

/** \brief 保存大数数字
 *
 * \param num huint12288_t* 大数
 * \param uint64_num uint64_t* 数字
 *
 */
void huint12288_store_uint64(const huint12288_t *num,uint64_t* uint64_num);

/** \brief 复制
 *
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 *
 */
void huint12288_copy(huint12288_t *dst,const huint12288_t *src);

/** \brief 按位非
 *
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 *
 */
void huint12288_bitwise_not(huint12288_t *dst,const huint12288_t *src);

/** \brief 按位与
 *
 * \param dst huint12288_t* 目标大数
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_bitwise_and(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 按位或
 *
 * \param dst huint12288_t* 目标大数
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_bitwise_or(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 按位异或
 *
 * \param dst huint12288_t* 目标大数
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_bitwise_xor(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 比较
 *
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 * \return int 0=相等，1=源大数1大于源大数2,-1表示源大数2大于源大数1，-2=参数出错
 *
 */
int huint12288_compare(const huint12288_t *src1,const huint12288_t *src2);

/** \brief 求补码
 *
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 *
 */
void huint12288_complement(huint12288_t *dst,const huint12288_t *src);

/** \brief 左移
 *
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 * \param bits size_t 左移位数
 *
 */
void huint12288_left_shift(huint12288_t *dst,const huint12288_t *src,size_t bits);

/** \brief 右移
 *
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 * \param bits size_t 右移位数
 *
 */
void huint12288_right_shift(huint12288_t *dst,const huint12288_t *src,size_t bits);

/** \brief 设置位
 *
 * \param dst huint12288_t* 目标大数
 * \param bits size_t 位
 *
 */
void huint12288_bit_set(huint12288_t *dst,size_t bits);

/** \brief 清除位
 *
 * \param dst huint12288_t* 目标大数
 * \param bits size_t 位
 *
 */
void huint12288_bit_clear(huint12288_t *dst,size_t bits);

/** \brief 获取位
 *
 * \param dst huint12288_t* 目标大数
 * \param bits size_t 位
 * \return bool 位上的值
 *
 */
bool huint12288_bit(const huint12288_t *dst,size_t bits);

/** \brief 前导0的个数
 *
 * \param dst huint12288_t* 目标大数
 * \return size_t 前导0的个数
 *
 */
size_t huint12288_clz(const huint12288_t *dst);

/** \brief 尾部0的个数
 *
 * \param dst huint12288_t* 目标大数
 * \return size_t 前导0的个数
 *
 */
size_t huint12288_ctz(const huint12288_t *dst);


/** \brief 判断大数是否为0
 *
 * \param src const huint12288_t* 源大数
 * \return bool 是否为0（源大数为空时返回false）
 *
 */
bool huint12288_t_is_zero(const huint12288_t * src);

/** \brief 判断大数是否为1
 *
 * \param src const huint12288_t* 源大数
 * \return bool 是否为1（源大数为空时返回false）
 *
 */
bool huint12288_t_is_one(const huint12288_t * src);

/** \brief 加
 *
 * \param dst huint12288_t* 目标大数
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_add(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);


/** \brief 减
 *
 * \param dst huint12288_t* 目标大数,dst=src1-src2
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_sub(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);


typedef struct huint12288_state huint12288_state_t;
struct huint12288_state
{
    huint12288_t state[8];        /**< 固定采用8个寄存器 */
};

/** \brief 乘
 *
 * \param state huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数,dst=src1*src2
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_mul(huint12288_t *state,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 乘(采用栈作为临时变量存储)
 *
 * \param dst huint12288_t* 目标大数,dst=src1*src2
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_mul_with_stack(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 乘(外部分配的状态寄存器)
 *
 * \param state huint12288_state_t * 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数,dst=src1*src2
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_mul_with_external_state(huint12288_state_t *state,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);


/** \brief 除
 *
 * \param state huint12288_t* 状态值，存储余数。state=src1%src2
 * \param state1 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数,dst=src1/src2
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_div(huint12288_t *state,huint12288_t *state1,huint12288_t *state2,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 除(采用栈作为临时变量存储)
 *
 * \param mod huint12288_t* 状态值，存储余数。mod=src1%src2
 * \param dst huint12288_t* 目标大数,dst=src1/src2
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_div_with_stack(huint12288_t *mod,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 除(外部分配的状态寄存器)
 *
 * \param state huint12288_state_t * 状态值，用于中间状态存储,不可为空
 * \param mod huint12288_t* 状态值，存储余数。mod=src1%src2
 * \param dst huint12288_t* 目标大数,dst=src1/src2
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_div_with_external_state(huint12288_state_t * state,huint12288_t *mod,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);


/** \brief 幂函数
 *
 * \param state huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数,dst=src1的src2次方
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_power(huint12288_t *state,huint12288_t *state1,huint12288_t *state2,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);


/** \brief 幂函数(采用栈作为临时变量存储)
 *
 * \param dst huint12288_t* 目标大数,dst=src1的src2次方
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_power_with_stack(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);


/** \brief 幂函数(外部分配的状态寄存器)
 *
 * \param state huint12288_state_t * 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数,dst=src1的src2次方
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_power_with_external_state(huint12288_state_t * state,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 求根
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param state huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state3 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state4 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 * \param index size_t 指数，不可为0
 *
 */
void huint12288_root(huint12288_t *state,huint12288_t *state1,huint12288_t *state2,huint12288_t *state3,huint12288_t *state4,huint12288_t *dst,const huint12288_t *src,size_t index);


/** \brief 求根(采用栈作为临时变量存储)
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 * \param index size_t 指数,不可为0
 *
 */
void huint12288_root_with_stack(huint12288_t *dst,const huint12288_t *src,size_t index);

/** \brief 求根(外部分配的状态寄存器)
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param state huint12288_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数
 * \param src const huint12288_t* 源大数
 * \param index size_t 指数
 *
 */
void huint12288_root_with_external_state(huint12288_state_t * state,huint12288_t *dst,const huint12288_t *src,size_t index);

/** \brief 幂取模函数（常用于RSA等加密算法）
 *
 * \param state huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param state3 huint12288_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 * \param src3 const huint12288_t* 源大数3
 *
 */
void huint12288_power_mod(huint12288_t *state,huint12288_t *state1,huint12288_t *state2,huint12288_t *state3,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2,const huint12288_t *src3);

/** \brief 幂取模函数（常用于RSA等加密算法,采用栈作为临时变量存储）
 *
 * \param dst huint12288_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 * \param src3 const huint12288_t* 源大数3
 *
 */
void huint12288_power_mod_with_stack(huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2,const huint12288_t *src3);

/** \brief 幂取模函数（常用于RSA等加密算法,外部分配的状态寄存器）
 *
 * \param state huint12288_state_t * 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 * \param src3 const huint12288_t* 源大数3
 *
 */
void huint12288_power_mod_with_external_state(huint12288_state_t * state,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2,const huint12288_t *src3);


/** \brief 辗转向除法
 *
 * \param state huint12288_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint12288_t* 目标大数
 * \param src1 const huint12288_t* 源大数1
 * \param src2 const huint12288_t* 源大数2
 *
 */
void huint12288_gcd(huint12288_state_t * state,huint12288_t *dst,const huint12288_t *src1,const huint12288_t *src2);

/** \brief 获取十进制数的位数（从最高非0位开始计算，通常用于打印）
 *
 * 注意：此函数需要注意溢出问题
 * \param state huint12288_state_t* 状态值，用于中间状态存储,不可为空
 * \param src const huint12288_t*  源大数
 * \return size_t 获取十进制数的位数(从最高非0位开始计算，通常用于打印）
 *
 */
size_t huint12288_dec_number_count(huint12288_state_t * state,const huint12288_t *src);

/** \brief 获取十进制数的位上的值
 *
 * 注意：此函数需要注意溢出问题
 * \param state huint12288_state_t* 状态值，用于中间状态存储,不可为空
 * \param src const huint12288_t* 源大数
 * \param index size_t 引索
 * \return size_t 十进制位上的值(0~9)
 *
 */
size_t huint12288_dec_number(huint12288_state_t * state,const huint12288_t *src,size_t index);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HUINT12288_H__
