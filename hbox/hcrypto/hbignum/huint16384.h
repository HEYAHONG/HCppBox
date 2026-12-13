/***************************************************************
 * Name:      huint16384.h
 * Purpose:   声明huint16384接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-23
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HUINT16384_H__
#define __HUINT16384_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HUINT16384_BITS_COUNT 16384

typedef struct huint16384 huint16384_t;
struct huint16384
{
    uint32_t val[(HUINT16384_BITS_COUNT/(sizeof(uint32_t)*8))+((HUINT16384_BITS_COUNT%(sizeof(uint32_t)*8))!=0?1:0)];
};


/** \brief 从字节中加载大数
 *
 * \param num huint16384_t* 大数指针
 * \param bytes const uint8_t* 字节（小端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint16384_load(huint16384_t *num,const uint8_t *bytes,size_t bytes_count);

/** \brief 从字节中加载大数
 *
 * \param num huint16384_t* 大数指针
 * \param bytes const uint8_t* 字节（大端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint16384_load_be(huint16384_t *num,const uint8_t *bytes,size_t bytes_count);


/** \brief 从数字中加载大数
 *
 * \param num huint16384_t* 大数
 * \param uint32_num uint32_t 数字
 *
 */
void huint16384_load_uint32(huint16384_t *num,uint32_t uint32_num);

/** \brief 从数字中加载大数
 *
 * \param num huint16384_t* 大数
 * \param uint64_num uint64_t 数字
 *
 */
void huint16384_load_uint64(huint16384_t *num,uint64_t uint64_num);

/** \brief 保存大数到字节
 *
 * \param num huint16384_t* 大数指针
 * \param bytes uint8_t* 字节（小端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint16384_store(huint16384_t *num,uint8_t *bytes,size_t bytes_count);


/** \brief 保存大数到字节
 *
 * \param num huint16384_t* 大数指针
 * \param bytes uint8_t* 字节（大端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huint16384_store_be(huint16384_t *num,uint8_t *bytes,size_t bytes_count);


/** \brief 保存大数数字
 *
 * \param num huint16384_t* 大数
 * \param uint32_num uint32_t* 数字
 *
 */
void huint16384_store_uint32(const huint16384_t *num,uint32_t* uint32_num);

/** \brief 保存大数数字
 *
 * \param num huint16384_t* 大数
 * \param uint64_num uint64_t* 数字
 *
 */
void huint16384_store_uint64(const huint16384_t *num,uint64_t* uint64_num);

/** \brief 复制
 *
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 *
 */
void huint16384_copy(huint16384_t *dst,const huint16384_t *src);

/** \brief 按位非
 *
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 *
 */
void huint16384_bitwise_not(huint16384_t *dst,const huint16384_t *src);

/** \brief 按位与
 *
 * \param dst huint16384_t* 目标大数
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_bitwise_and(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 按位或
 *
 * \param dst huint16384_t* 目标大数
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_bitwise_or(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 按位异或
 *
 * \param dst huint16384_t* 目标大数
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_bitwise_xor(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 比较
 *
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 * \return int 0=相等，1=源大数1大于源大数2,-1表示源大数2大于源大数1，-2=参数出错
 *
 */
int huint16384_compare(const huint16384_t *src1,const huint16384_t *src2);

/** \brief 求补码
 *
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 *
 */
void huint16384_complement(huint16384_t *dst,const huint16384_t *src);

/** \brief 左移
 *
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 * \param bits size_t 左移位数
 *
 */
void huint16384_left_shift(huint16384_t *dst,const huint16384_t *src,size_t bits);

/** \brief 右移
 *
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 * \param bits size_t 右移位数
 *
 */
void huint16384_right_shift(huint16384_t *dst,const huint16384_t *src,size_t bits);

/** \brief 设置位
 *
 * \param dst huint16384_t* 目标大数
 * \param bits size_t 位
 *
 */
void huint16384_bit_set(huint16384_t *dst,size_t bits);

/** \brief 清除位
 *
 * \param dst huint16384_t* 目标大数
 * \param bits size_t 位
 *
 */
void huint16384_bit_clear(huint16384_t *dst,size_t bits);

/** \brief 获取位
 *
 * \param dst huint16384_t* 目标大数
 * \param bits size_t 位
 * \return bool 位上的值
 *
 */
bool huint16384_bit(const huint16384_t *dst,size_t bits);

/** \brief 前导0的个数
 *
 * \param dst huint16384_t* 目标大数
 * \return size_t 前导0的个数
 *
 */
size_t huint16384_clz(const huint16384_t *dst);

/** \brief 尾部0的个数
 *
 * \param dst huint16384_t* 目标大数
 * \return size_t 前导0的个数
 *
 */
size_t huint16384_ctz(const huint16384_t *dst);


/** \brief 判断大数是否为0
 *
 * \param src const huint16384_t* 源大数
 * \return bool 是否为0（源大数为空时返回false）
 *
 */
bool huint16384_t_is_zero(const huint16384_t * src);

/** \brief 判断大数是否为1
 *
 * \param src const huint16384_t* 源大数
 * \return bool 是否为1（源大数为空时返回false）
 *
 */
bool huint16384_t_is_one(const huint16384_t * src);

/** \brief 加
 *
 * \param dst huint16384_t* 目标大数
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_add(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);


/** \brief 减
 *
 * \param dst huint16384_t* 目标大数,dst=src1-src2
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_sub(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);


typedef struct huint16384_state huint16384_state_t;
struct huint16384_state
{
    huint16384_t state[8];        /**< 固定采用8个寄存器 */
};

/** \brief 乘
 *
 * \param state huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数,dst=src1*src2
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_mul(huint16384_t *state,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 乘(采用栈作为临时变量存储)
 *
 * \param dst huint16384_t* 目标大数,dst=src1*src2
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_mul_with_stack(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 乘(外部分配的状态寄存器)
 *
 * \param state huint16384_state_t * 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数,dst=src1*src2
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_mul_with_external_state(huint16384_state_t *state,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);


/** \brief 除
 *
 * \param state huint16384_t* 状态值，存储余数。state=src1%src2
 * \param state1 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数,dst=src1/src2
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_div(huint16384_t *state,huint16384_t *state1,huint16384_t *state2,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 除(采用栈作为临时变量存储)
 *
 * \param mod huint16384_t* 状态值，存储余数。mod=src1%src2
 * \param dst huint16384_t* 目标大数,dst=src1/src2
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_div_with_stack(huint16384_t *mod,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 除(外部分配的状态寄存器)
 *
 * \param state huint16384_state_t * 状态值，用于中间状态存储,不可为空
 * \param mod huint16384_t* 状态值，存储余数。mod=src1%src2
 * \param dst huint16384_t* 目标大数,dst=src1/src2
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_div_with_external_state(huint16384_state_t * state,huint16384_t *mod,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);


/** \brief 幂函数
 *
 * \param state huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数,dst=src1的src2次方
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_power(huint16384_t *state,huint16384_t *state1,huint16384_t *state2,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);


/** \brief 幂函数(采用栈作为临时变量存储)
 *
 * \param dst huint16384_t* 目标大数,dst=src1的src2次方
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_power_with_stack(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);


/** \brief 幂函数(外部分配的状态寄存器)
 *
 * \param state huint16384_state_t * 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数,dst=src1的src2次方
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_power_with_external_state(huint16384_state_t * state,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 求根
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param state huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state3 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state4 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 * \param index size_t 指数，不可为0
 *
 */
void huint16384_root(huint16384_t *state,huint16384_t *state1,huint16384_t *state2,huint16384_t *state3,huint16384_t *state4,huint16384_t *dst,const huint16384_t *src,size_t index);


/** \brief 求根(采用栈作为临时变量存储)
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 * \param index size_t 指数,不可为0
 *
 */
void huint16384_root_with_stack(huint16384_t *dst,const huint16384_t *src,size_t index);

/** \brief 求根(外部分配的状态寄存器)
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param state huint16384_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数
 * \param src const huint16384_t* 源大数
 * \param index size_t 指数
 *
 */
void huint16384_root_with_external_state(huint16384_state_t * state,huint16384_t *dst,const huint16384_t *src,size_t index);

/** \brief 幂取模函数（常用于RSA等加密算法）
 *
 * \param state huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param state3 huint16384_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 * \param src3 const huint16384_t* 源大数3
 *
 */
void huint16384_power_mod(huint16384_t *state,huint16384_t *state1,huint16384_t *state2,huint16384_t *state3,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2,const huint16384_t *src3);

/** \brief 幂取模函数（常用于RSA等加密算法,采用栈作为临时变量存储）
 *
 * \param dst huint16384_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 * \param src3 const huint16384_t* 源大数3
 *
 */
void huint16384_power_mod_with_stack(huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2,const huint16384_t *src3);

/** \brief 幂取模函数（常用于RSA等加密算法,外部分配的状态寄存器）
 *
 * \param state huint16384_state_t * 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 * \param src3 const huint16384_t* 源大数3
 *
 */
void huint16384_power_mod_with_external_state(huint16384_state_t * state,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2,const huint16384_t *src3);


/** \brief 辗转向除法
 *
 * \param state huint16384_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huint16384_t* 目标大数
 * \param src1 const huint16384_t* 源大数1
 * \param src2 const huint16384_t* 源大数2
 *
 */
void huint16384_gcd(huint16384_state_t * state,huint16384_t *dst,const huint16384_t *src1,const huint16384_t *src2);

/** \brief 获取十进制数的位数（从最高非0位开始计算，通常用于打印）
 *
 * 注意：此函数需要注意溢出问题
 * \param state huint16384_state_t* 状态值，用于中间状态存储,不可为空
 * \param src const huint16384_t*  源大数
 * \return size_t 获取十进制数的位数(从最高非0位开始计算，通常用于打印）
 *
 */
size_t huint16384_dec_number_count(huint16384_state_t * state,const huint16384_t *src);

/** \brief 获取十进制数的位上的值
 *
 * 注意：此函数需要注意溢出问题
 * \param state huint16384_state_t* 状态值，用于中间状态存储,不可为空
 * \param src const huint16384_t* 源大数
 * \param index size_t 引索
 * \return size_t 十进制位上的值(0~9)
 *
 */
size_t huint16384_dec_number(huint16384_state_t * state,const huint16384_t *src,size_t index);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HUINT16384_H__
