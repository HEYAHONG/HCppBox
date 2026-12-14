/***************************************************************
 * Name:      huintdynamic.h
 * Purpose:   声明huintdynamic接口（动态宽度无符号大数）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-23
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HUINTDYNAMIC_H__
#define __HUINTDYNAMIC_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"
#include "stddef.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HUINTDYNAMIC_FIXED_WORDS 4

typedef struct huintdynamic huintdynamic_t;
/*
 * 动态大数头部。
 * append_count表示val[4]之后连续存放的附加uint32_t字数（不含固定4字），
 * 总字数=4+append_count，总位数=总字数*32，表示实际分配容量位数（32位对齐）。
 *
 * 请求位数(bits_count)与实际容量位数(huintdynamic_bits_count返回值)的区分：
 * - bits_count <= 128：实际容量固定为4个uint32_t（128位）；
 * - bits_count > 128：实际容量至少为bits_count+32位，再按32位整数倍向上对齐，
 *   即字数=ceil((bits_count+32)/32)，例如129->192位、256->288位、512->544位。
 * 因此大于128位的动态大数至少多分配32位空间，实际容量可能大于请求位数。
 * 缓冲区实际大小应使用huintdynamic_size(bits_count)计算，不能使用sizeof(huintdynamic_t)。
 *
 * 使用约束：
 * - 本组件不进行任何堆分配，临时空间由调用方提供（显式state、显式临时大数或外部state块）。
 * - 不支持临时动态大数/state位数小于参数动态大数位数的计算；调用方在计算前需统一位数，
 *   保证计算过程中临时变量容量足够。
 * - 各显式state函数与_with_external_state的state容量不得小于参与运算操作数/目标中的
 *   最大位宽；容量不足属于不支持用法（实现会安全失败且不破坏输出）。
 * - huintdynamic_copy支持不同位宽大数之间赋值：目标较宽时高位补0，目标较窄时截断，
 *   且不改变源大数；其他运算不要求支持不同位数混算（实现仍保证不越界）。
 * - append_count损坏（导致总字数或words*4溢出）视为非法对象，依赖字数的接口安全返回且不越界；
 *   序列化接口对容量与长字节的截断/补零语义见各函数说明。
 */
struct huintdynamic
{
    size_t append_count;                       /**< 尾部附加uint32_t个数（不含固定4个） */
    uint32_t val[HUINTDYNAMIC_FIXED_WORDS];    /**< 结构体尾部固定4个uint32_t，其后连续存放附加字 */
};

/** \brief 计算容纳指定位数（请求位数）的大数所需字节数
 *
 * bits_count<=128时容量固定为4个uint32_t（128位）；bits_count>128时实际容量
 * 至少为bits_count+32位并按32位向上对齐（字数=ceil((bits_count+32)/32)）。
 * 返回值包含结构体、尾部附加字以及连续state块所需的对齐填充。
 * bits_count+32发生溢出时返回0。
 *
 * \param bits_count size_t 请求位数
 * \return size_t 所需字节数，溢出返回0
 */
size_t huintdynamic_size(size_t bits_count);

/** \brief 在用户缓冲区中初始化大数
 *
 * 校验buffer非NULL、按要求对齐、buffer_size不小于huintdynamic_size(bits_count)
 * 且bits_count不溢出；成功时按实际容量设置append_count并清零全部数值字
 * （bits_count<=128容量128位；bits_count>128容量至少为bits_count+32位向上对齐32位）。
 * 本组件不进行任何堆分配，临时空间由调用方通过显式state或临时大数提供。
 * 失败时返回NULL且不越界写。
 *
 * \param buffer void* 用户提供的缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits_count size_t 请求位数
 * \return huintdynamic_t* 成功返回初始化后的大数指针，失败返回NULL
 */
huintdynamic_t *huintdynamic_init(void *buffer,size_t buffer_size,size_t bits_count);

/** \brief 获取大数的总字数
 *
 * \param num const huintdynamic_t* 大数指针
 * \return size_t 总字数（4+append_count），参数为空或字数/字节数溢出返回0
 */
size_t huintdynamic_words_count(const huintdynamic_t *num);

/** \brief 获取大数的实际容量位数
 *
 * 返回按32位对齐后的实际分配容量位数（总字数*32），可能大于初始化时请求的位数。
 *
 * \param num const huintdynamic_t* 大数指针
 * \return size_t 实际容量位数（总字数*32），参数为空或溢出返回0
 */
size_t huintdynamic_bits_count(const huintdynamic_t *num);

/** \brief 从字节中加载大数
 *
 * 小端模式。bytes_count==0（bytes非NULL）时清零全部数值字，即加载为0。
 * 字节长度超过大数容量时忽略超容量的高位字节（只保留低位部分）。
 * num或bytes为NULL、或对象字数非法（append_count损坏导致字数或字节数溢出）时不修改。
 *
 * \param num huintdynamic_t* 大数指针
 * \param bytes const uint8_t* 字节（小端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huintdynamic_load(huintdynamic_t *num,const uint8_t *bytes,size_t bytes_count);

/** \brief 从字节中加载大数
 *
 * 大端模式。bytes_count==0（bytes非NULL）时清零全部数值字，即加载为0。
 * 字节长度超过大数容量时丢弃高位多余字节（保留输入尾部低位部分），高字补0。
 * num或bytes为NULL、或对象字数非法（append_count损坏导致字数或字节数溢出）时不修改。
 *
 * \param num huintdynamic_t* 大数指针
 * \param bytes const uint8_t* 字节（大端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huintdynamic_load_be(huintdynamic_t *num,const uint8_t *bytes,size_t bytes_count);

/** \brief 从数字中加载大数
 *
 * \param num huintdynamic_t* 大数
 * \param uint32_num uint32_t 数字
 *
 */
void huintdynamic_load_uint32(huintdynamic_t *num,uint32_t uint32_num);

/** \brief 从数字中加载大数
 *
 * \param num huintdynamic_t* 大数
 * \param uint64_num uint64_t 数字
 *
 */
void huintdynamic_load_uint64(huintdynamic_t *num,uint64_t uint64_num);

/** \brief 保存大数到字节
 *
 * 小端模式。最多写入min(bytes_count, 容量字数*4)字节，仅写入低位部分；
 * bytes_count超过容量时，超出容量的尾部字节不会被本函数写入（保持调用方原值）。
 * num或bytes为NULL、或对象字数非法（append_count损坏导致字数或字节数溢出）时不写入。
 *
 * \param num huintdynamic_t* 大数指针
 * \param bytes uint8_t* 字节（小端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huintdynamic_store(huintdynamic_t *num,uint8_t *bytes,size_t bytes_count);

/** \brief 保存大数到字节
 *
 * 大端模式。bytes_count超过容量时，先在输出前部高位补0，再写入容量内的低位字节；
 * bytes_count小于容量时仅写入低bytes_count字节（位于输出末尾）。不修改超容量范围外的数据。
 * num或bytes为NULL、或对象字数非法（append_count损坏导致字数或字节数溢出）时不写入。
 *
 * \param num huintdynamic_t* 大数指针
 * \param bytes uint8_t* 字节（大端模式）
 * \param bytes_count size_t 字节长度
 *
 */
void huintdynamic_store_be(huintdynamic_t *num,uint8_t *bytes,size_t bytes_count);

/** \brief 保存大数数字
 *
 * \param num const huintdynamic_t* 大数
 * \param uint32_num uint32_t* 数字
 *
 */
void huintdynamic_store_uint32(const huintdynamic_t *num,uint32_t* uint32_num);

/** \brief 保存大数数字
 *
 * \param num const huintdynamic_t* 大数
 * \param uint64_num uint64_t* 数字
 *
 */
void huintdynamic_store_uint64(const huintdynamic_t *num,uint64_t* uint64_num);

/** \brief 复制/赋值（支持不同位宽）
 *
 * 以目标大数实际容量字数为工作宽度：目标宽度>=源宽度时高位补0，
 * 目标宽度<源宽度时按目标宽度截断，且不改变源大数。
 * 支持128<->256<->512及不同bits_count产生的不同容量之间赋值。
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src const huintdynamic_t* 源大数
 *
 */
void huintdynamic_copy(huintdynamic_t *dst,const huintdynamic_t *src);

/** \brief 按位非
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src const huintdynamic_t* 源大数
 *
 */
void huintdynamic_bitwise_not(huintdynamic_t *dst,const huintdynamic_t *src);

/** \brief 按位与
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_bitwise_and(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 按位或
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_bitwise_or(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 按位异或
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_bitwise_xor(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 比较
 *
 * 使用两操作数最大字数，缺失字按0处理。
 *
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 * \return int 0=相等，1=源大数1大于源大数2,-1表示源大数2大于源大数1，-2=参数出错
 *
 */
int huintdynamic_compare(const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 求补码
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src const huintdynamic_t* 源大数
 *
 */
void huintdynamic_complement(huintdynamic_t *dst,const huintdynamic_t *src);

/** \brief 左移
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src const huintdynamic_t* 源大数
 * \param bits size_t 左移位数
 *
 */
void huintdynamic_left_shift(huintdynamic_t *dst,const huintdynamic_t *src,size_t bits);

/** \brief 右移
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src const huintdynamic_t* 源大数
 * \param bits size_t 右移位数
 *
 */
void huintdynamic_right_shift(huintdynamic_t *dst,const huintdynamic_t *src,size_t bits);

/** \brief 设置位
 *
 * \param dst huintdynamic_t* 目标大数
 * \param bits size_t 位
 *
 */
void huintdynamic_bit_set(huintdynamic_t *dst,size_t bits);

/** \brief 清除位
 *
 * \param dst huintdynamic_t* 目标大数
 * \param bits size_t 位
 *
 */
void huintdynamic_bit_clear(huintdynamic_t *dst,size_t bits);

/** \brief 获取位
 *
 * \param dst const huintdynamic_t* 目标大数
 * \param bits size_t 位
 * \return bool 位上的值
 *
 */
bool huintdynamic_bit(const huintdynamic_t *dst,size_t bits);

/** \brief 前导0的个数
 *
 * 有效对象全0时返回总位数(words*32)；dst为NULL或对象字数非法时返回0。
 * 注意：固定宽度huint在NULL时通常返回满位宽，动态宽度对象为空时无法确定位宽，
 * 为兼容既有测试契约保留返回0；调用方需先判空，不能直接依赖NULL返回值做跨类型替换。
 *
 * \param dst const huintdynamic_t* 目标大数
 * \return size_t 前导0的个数
 *
 */
size_t huintdynamic_clz(const huintdynamic_t *dst);

/** \brief 尾部0的个数
 *
 * 有效对象全0时返回总位数(words*32)；dst为NULL或对象字数非法时返回0。
 * 注意：固定宽度huint在NULL时通常返回满位宽，动态宽度对象为空时无法确定位宽，
 * 为兼容既有测试契约保留返回0；调用方需先判空，不能直接依赖NULL返回值做跨类型替换。
 *
 * \param dst const huintdynamic_t* 目标大数
 * \return size_t 尾部0的个数
 *
 */
size_t huintdynamic_ctz(const huintdynamic_t *dst);

/** \brief 判断大数是否为0
 *
 * \param src const huintdynamic_t* 源大数
 * \return bool 是否为0（源大数为空时返回false）
 *
 */
bool huintdynamic_t_is_zero(const huintdynamic_t *src);

/** \brief 判断大数是否为1
 *
 * \param src const huintdynamic_t* 源大数
 * \return bool 是否为1（源大数为空时返回false）
 *
 */
bool huintdynamic_t_is_one(const huintdynamic_t *src);

/** \brief 加
 *
 * \param dst huintdynamic_t* 目标大数
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_add(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 减
 *
 * \param dst huintdynamic_t* 目标大数,dst=src1-src2
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_sub(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

typedef struct huintdynamic_state huintdynamic_state_t;
/*
 * huintdynamic_state为用户缓冲区中连续存放的8个同宽动态大数块，
 * 每块间距为huintdynamic_size(bits_count)，总大小为huintdynamic_state_size(bits_count)。
 * 本组件不进行堆分配，需要临时空间的运算由调用方提供state或显式临时大数。
 */
struct huintdynamic_state
{
    huintdynamic_t state[1];        /**< 首个块，用于保证对齐及偏移 */
};

/** \brief 计算8块动态大数状态所需字节数
 *
 * 每块按与huintdynamic_size相同的容量规则分配（>128位至少+32位），
 * 总字节数为8*huintdynamic_size(bits_count)。
 *
 * \param bits_count size_t 每块请求位数
 * \return size_t 所需字节数，溢出返回0
 */
size_t huintdynamic_state_size(size_t bits_count);

/** \brief 在用户缓冲区中初始化8块动态大数状态
 *
 * 校验buffer非NULL、按huintdynamic_state_t对齐、buffer_size不小于
 * huintdynamic_state_size(bits_count)；成功时初始化8个连续同宽块（容量规则同上）。
 * 用于_with_external_state时state块容量不得小于参与运算操作数/目标的最大位宽。
 * 失败时返回NULL且不越界写。
 *
 * \param buffer void* 用户提供的缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits_count size_t 每块请求位数
 * \return huintdynamic_state_t* 成功返回状态指针，失败返回NULL
 */
huintdynamic_state_t *huintdynamic_state_init(void *buffer,size_t buffer_size,size_t bits_count);

/** \brief 乘
 *
 * \param state huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数,dst=src1*src2
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_mul(huintdynamic_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 乘(外部分配的状态寄存器)
 *
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数,dst=src1*src2
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_mul_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 除
 *
 * \param state huintdynamic_t* 状态值，存储余数。state=src1%src2
 * \param state1 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数,dst=src1/src2
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_div(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 除(外部分配的状态寄存器)
 *
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param mod huintdynamic_t* 状态值，存储余数。mod=src1%src2，可为NULL
 * \param dst huintdynamic_t* 目标大数,dst=src1/src2
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_div_with_external_state(huintdynamic_state_t *state,huintdynamic_t *mod,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 幂函数
 *
 * \param state huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数,dst=src1的src2次方
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_power(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 幂函数(外部分配的状态寄存器)
 *
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数,dst=src1的src2次方
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_power_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 求根
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param state huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state3 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state4 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数
 * \param src const huintdynamic_t* 源大数
 * \param index size_t 指数，不可为0
 *
 */
void huintdynamic_root(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *state3,huintdynamic_t *state4,huintdynamic_t *dst,const huintdynamic_t *src,size_t index);

/** \brief 求根(外部分配的状态寄存器)
 *
 * 注意：此函数求的是根的整数部分，小数部分将舍弃
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数
 * \param src const huintdynamic_t* 源大数
 * \param index size_t 指数
 *
 */
void huintdynamic_root_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src,size_t index);

/** \brief 幂取模函数（常用于RSA等加密算法）
 *
 * \param state huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state1 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state2 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param state3 huintdynamic_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 * \param src3 const huintdynamic_t* 源大数3
 *
 */
void huintdynamic_power_mod(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *state3,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2,const huintdynamic_t *src3);

/** \brief 幂取模函数（常用于RSA等加密算法,外部分配的状态寄存器）
 *
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数,dst=src1的src2次方对src3取模
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 * \param src3 const huintdynamic_t* 源大数3
 *
 */
void huintdynamic_power_mod_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2,const huintdynamic_t *src3);

/** \brief 辗转相除法
 *
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param dst huintdynamic_t* 目标大数
 * \param src1 const huintdynamic_t* 源大数1
 * \param src2 const huintdynamic_t* 源大数2
 *
 */
void huintdynamic_gcd(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2);

/** \brief 获取十进制数的位数（从最高非0位开始计算，通常用于打印）
 *
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param src const huintdynamic_t* 源大数
 * \return size_t 获取十进制数的位数(从最高非0位开始计算，通常用于打印）
 *
 */
size_t huintdynamic_dec_number_count(huintdynamic_state_t *state,const huintdynamic_t *src);

/** \brief 获取十进制数的位上的值
 *
 * \param state huintdynamic_state_t* 状态值，用于中间状态存储,不可为空
 * \param src const huintdynamic_t* 源大数
 * \param index size_t 引索
 * \return size_t 十进制位上的值(0~9)
 *
 */
size_t huintdynamic_dec_number(huintdynamic_state_t *state,const huintdynamic_t *src,size_t index);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HUINTDYNAMIC_H__
