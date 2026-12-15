/***************************************************************
 * Name:      hgf2m.h
 * Purpose:   声明GF(2^m)有限域运算接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HGF2M_H__
#define __HGF2M_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * 本组件实现多项式基的GF(2^m)运算,元素采用大端、固定ceil(m/8)字节编码。
 *
 * 约减多项式为p(x)=x^m+...+1,由调用方以多项式基字节给出,其最高位为x^m,
 * 常数项必须为1。m为8的倍数时p需额外包含x^m所在的最高字节。
 */

#define HGF2M_MAX_BYTES         (72)                            /**< 最大字节数,对应576位 */
#define HGF2M_MAX_LIMBS         (HGF2M_MAX_BYTES/(sizeof(uint64_t))) /**< 最大64位字数 */
#define HGF2M_MAX_TERMS         (4)                             /**< 约减多项式除x^m外最多非零项数 */

typedef struct hgf2m_field hgf2m_field_t;
struct hgf2m_field
{
    uint32_t m;                                     /**< 域扩张次数m */
    uint32_t bytes;                                 /**< 元素字节数,ceil(m/8) */
    uint32_t nterms;                                /**< 约减多项式除x^m外的非零项数,含常数项 */
    uint32_t terms[HGF2M_MAX_TERMS];                /**< 约减多项式除x^m外的非零项指数,升序 */
};

typedef struct hgf2m hgf2m_t;
struct hgf2m
{
    uint64_t limb[HGF2M_MAX_LIMBS];                 /**< 64位字,低位在前 */
};

/** \brief 初始化域参数
 *
 * \param field hgf2m_field_t* 域参数
 * \param p const uint8_t* 约减多项式,大端模式
 * \param p_length size_t 约减多项式字节数
 * \return bool 是否成功
 *
 */
bool hgf2m_field_init(hgf2m_field_t *field,const uint8_t *p,size_t p_length);

/** \brief 从大端字节加载元素
 *
 * \param result hgf2m_t* 元素
 * \param field const hgf2m_field_t* 域参数
 * \param bytes const uint8_t* 大端字节,长度为field->bytes
 * \return bool 是否成功,元素超出2^m时返回false
 *
 */
bool hgf2m_from_bytes(hgf2m_t *result,const hgf2m_field_t *field,const uint8_t *bytes);

/** \brief 导出元素为大端字节
 *
 * \param bytes uint8_t* 大端字节输出,长度为field->bytes
 * \param field const hgf2m_field_t* 域参数
 * \param value const hgf2m_t* 元素
 *
 */
void hgf2m_to_bytes(uint8_t *bytes,const hgf2m_field_t *field,const hgf2m_t *value);

void hgf2m_set_zero(hgf2m_t *result);
void hgf2m_set_one(hgf2m_t *result);
bool hgf2m_is_zero(const hgf2m_t *value);
bool hgf2m_is_one(const hgf2m_t *value);
bool hgf2m_is_odd(const hgf2m_t *value);
bool hgf2m_equal(const hgf2m_t *left,const hgf2m_t *right);

/** \brief 加法(减法),即按位异或
 *
 */
void hgf2m_add(hgf2m_t *result,const hgf2m_t *left,const hgf2m_t *right);

/** \brief 乘法
 *
 */
void hgf2m_mul(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *left,const hgf2m_t *right);

/** \brief 平方
 *
 */
void hgf2m_sqr(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value);

/** \brief 求逆
 *
 * \param result hgf2m_t* 逆元素
 * \param field const hgf2m_field_t* 域参数
 * \param value const hgf2m_t* 元素
 * \return bool 是否成功,零元素返回false
 *
 */
bool hgf2m_inv(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value);

/** \brief 求平方根
 *
 * \param result hgf2m_t* 平方根
 * \param field const hgf2m_field_t* 域参数
 * \param value const hgf2m_t* 元素
 * \return bool 是否成功,非平方元返回false
 *
 */
bool hgf2m_sqrt(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value);

/** \brief 求解二次方程z^2+z=value
 *
 * 奇数m采用半迹(half-trace)方法,偶数m采用确定性线性化求解。
 *
 * \param result hgf2m_t* 解
 * \param field const hgf2m_field_t* 域参数
 * \param value const hgf2m_t* 方程右侧
 * \return bool 是否有解
 *
 */
bool hgf2m_quadratic_solve(hgf2m_t *result,const hgf2m_field_t *field,const hgf2m_t *value);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HGF2M_H__
