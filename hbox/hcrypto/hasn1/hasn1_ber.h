/***************************************************************
 * Name:      hasn1_ber.h
 * Purpose:   声明hasn1_ber接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HASN1_BER_H__
#define __HASN1_BER_H__
#include "../../hdefaults.h"
#include "stdint.h"
#include "stdlib.h"
#include "stdbool.h"
#include "string.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 *  BER传输TLV三元组<Type,Length, Value>，其中三元组内部采用大端模式。
 */

typedef enum
{
    HASN1_BER_TYPE_CLASS_UNIVERSAL              = 0<<6,
    HASN1_BER_TYPE_CLASS_APPLICATION            = 1<<6,
    HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC       = 2<<6,
    HASN1_BER_TYPE_CLASS_PRIVATE                = 3<<6
}   hasn1_ber_type_class_t;  /**< 类，一般占用类型字节(第1个)的[6,7] */

typedef enum
{
    HASN1_BER_TYPE_PRIMITIVE                    = 0 << 5,
    HASN1_BER_TYPE_CONSTRUCTED                  = 1 << 5
}   hasn1_ber_type_p_c_t; /**< 结构类型，一般占用类型字节(第1个)的位5 */

typedef enum
{
    HASN1_BER_TYPE_TAG_BER_RESEVED_0            = 0,
    HASN1_BER_TYPE_TAG_BOOLEAN                  = 1,
    HASN1_BER_TYPE_TAG_INTEGER                  = 2,
    HASN1_BER_TYPE_TAG_BITSTRING                = 3,
    HASN1_BER_TYPE_TAG_OCTETSTRING              = 4,
    HASN1_BER_TYPE_TAG_NULL                     = 5,
    HASN1_BER_TYPE_TAG_IDENTIFIER               = 6,
    HASN1_BER_TYPE_TAG_DESCRIPTION              = 7,
    HASN1_BER_TYPE_TAG_EXTERNAL                 = 8,
    HASN1_BER_TYPE_TAG_REAL                     = 9,
    HASN1_BER_TYPE_TAG_ENUMERATED               = 10,
    HASN1_BER_TYPE_TAG_EMBEDDED_PDV             = 11,
    HASN1_BER_TYPE_TAG_UTF8STRING               = 12,
    HASN1_BER_TYPE_TAG_RELATIVE_OID             = 13,
    HASN1_BER_TYPE_TAG_RESEVED_14               = 14,
    HASN1_BER_TYPE_TAG_RESEVED_15               = 15,
    HASN1_BER_TYPE_TAG_SEQUENCE                 = 16,       /**<  一般配合HASN1_BER_TYPE_CONSTRUCTED使用*/
    HASN1_BER_TYPE_TAG_SET                      = 17,       /**<  一般配合HASN1_BER_TYPE_CONSTRUCTED使用*/
    HASN1_BER_TYPE_TAG_NUMERICSTRING            = 18,
    HASN1_BER_TYPE_TAG_PRINTABLESTRING          = 19,
    HASN1_BER_TYPE_TAG_TELETEXSTRING            = 20,
    HASN1_BER_TYPE_TAG_VIDEOTEXSTRING           = 21,
    HASN1_BER_TYPE_TAG_IA5STRING                = 22,
    HASN1_BER_TYPE_TAG_UTC                      = 23,
    HASN1_BER_TYPE_TAG_GENERALIZEDTIME          = 24,
    HASN1_BER_TYPE_TAG_GRAPHICSTRING            = 25,
    HASN1_BER_TYPE_TAG_VISIBLESSTRING           = 26,
    HASN1_BER_TYPE_TAG_GENERALSTRING            = 27,
    HASN1_BER_TYPE_TAG_UNIVERSALSTRING          = 28,
    HASN1_BER_TYPE_TAG_CHARACTER_STRING         = 29,
    HASN1_BER_TYPE_TAG_BMPSTRING                = 30,
    HASN1_BER_TYPE_TAG_RESEVED_31               = 31,
    HASN1_BER_TYPE_TAG_FOLLOW_BYTES             = 31        /**< 标签将在紧接的字节给出，直到字节高位为0的字节结束 */
}   hasn1_ber_type_base_tag_t; /**< 标签,低5位.此枚举通常用于通用类 */

#ifndef HASN1_BER_TYPE_TAG_MAX_LENGTH
#define HASN1_BER_TYPE_TAG_MAX_LENGTH 10
#endif // HASN1_BER_TYPE_TAG_MAX_LENGTH

#ifndef HASN1_BER_DER_MAX_DEPTH
#define HASN1_BER_DER_MAX_DEPTH 64u
#endif // HASN1_BER_DER_MAX_DEPTH

#ifndef HASN1_BER_DER_MAX_ELEMENTS
#define HASN1_BER_DER_MAX_ELEMENTS 4096u
#endif // HASN1_BER_DER_MAX_ELEMENTS

typedef struct hasn1_ber_type hasn1_ber_type_t;
struct hasn1_ber_type
{
    uint8_t type;                                   /**< 类型 */
    uint8_t tag[HASN1_BER_TYPE_TAG_MAX_LENGTH];     /**< TAG,编码后的TAG。即结尾字节的最高位为0，其余字节的最高位为1 */
};

/** \brief 获取类
 *
 * \param type const hasn1_ber_type_t* 类型
 * \return hasn1_ber_type_class_t 类
 *
 */
hasn1_ber_type_class_t hasn1_ber_type_class_get(const hasn1_ber_type_t *type);

/** \brief 设置类
 *
 * \param type const hasn1_ber_type_t* 类型
 * \param type_class hasn1_ber_type_class_t 类
 *
 */
void hasn1_ber_type_class_set(hasn1_ber_type_t *type,const hasn1_ber_type_class_t type_class);


/** \brief 获取P_C
 *
 * \param type const hasn1_ber_type_t* 类型
 * \return hasn1_ber_type_p_c_t P_C
 *
 */
hasn1_ber_type_p_c_t hasn1_ber_type_p_c_get(const hasn1_ber_type_t *type);

/** \brief 设置P_C
 *
 * \param type const hasn1_ber_type_t* 类型
 * \param type_class hasn1_ber_type_p_c_t P_C
 *
 */
void hasn1_ber_type_p_c_set(hasn1_ber_type_t *type,const hasn1_ber_type_p_c_t type_p_c);

/** \brief 获取TAG
 *
 * \param type const hasn1_ber_type_t*  类型
 * \return uint64_t tag
 *
 */
uint64_t hasn1_ber_type_tag_get(const hasn1_ber_type_t *type);

/** \brief 设置TAG
 *
 * \param type const hasn1_ber_type_t* 类型
 * \param tag uint64_t tag
 *
 */
void hasn1_ber_type_tag_set(hasn1_ber_type_t *type,uint64_t tag);

/** \brief 从数据中提取类型
 *
 * \param type hasn1_ber_type_t*            类型
 * \param data const uint8_t*               数据（按照TLV三元组存放的数据）
 * \param data_length size_t                数据长度。
 * \return size_t 类型所占长度，0表示出错。
 *
 */
size_t hasn1_ber_type_get(hasn1_ber_type_t *type,const uint8_t *data,size_t data_length);

/** \brief 向数据中设置类型
 *
 * \param type const hasn1_ber_type_t*      类型
 * \param data uint8_t*                     数据（按照TLV三元组存放的数据）
 * \param data_length size_t                数据长度。
 * \return size_t 类型所占长度，0表示出错。
 *
 */
size_t hasn1_ber_type_set(const hasn1_ber_type_t *type,uint8_t *data,size_t data_length);

typedef struct  hasn1_ber_length hasn1_ber_length_t;
struct hasn1_ber_length
{
    uint64_t length;  /**< 本库默认支持64位长度,理论上BER支持更长的长度 */
};

/** \brief 从数据中提取长度
 *
 * \param length hasn1_ber_length_t*    长度
 * \param data const uint8_t*           数据（按照TLV三元组存放的数据）
 * \param data_length size_t            数据长度。
 * \return size_t 长度所占长度，0表示出错。
 *
 */
size_t hasn1_ber_length_get( hasn1_ber_length_t *length,const uint8_t *data,size_t data_length);


/** \brief 向数据中设置长度（需要先设置好类型）
 *
 * \param length const hasn1_ber_length_t*  长度(为NULL时表示动态长度)
 * \param data uint8_t*                     数据（按照TLV三元组存放的数据）
 * \param data_length size_t                数据长度。
 * \return size_t  长度所占长度，0表示出错。
 *
 */
size_t hasn1_ber_length_set(const hasn1_ber_length_t *length,uint8_t *data,size_t data_length);

typedef struct  hasn1_ber_value hasn1_ber_value_t;
struct  hasn1_ber_value
{
    const uint8_t *value;           /**< 值地址 */
    uint64_t length;                /**< 值长度,本库默认支持64位长度,理论上BER支持更长的长度 */
};

/** \brief 从数据中提取值
 *
 * \param length  hasn1_ber_value_t*    值
 * \param data const uint8_t*           数据（按照TLV三元组存放的数据）
 * \param data_length size_t            数据长度。
 * \return size_t 值所占长度（若为动态长度，包含末尾的两个00），0表示出错。
 *
 */
size_t hasn1_ber_value_get(hasn1_ber_value_t *value,const uint8_t *data,size_t data_length);


/** \brief 向数据中设置值（需要先设置好类型）
 *
 * \param length const hasn1_ber_value_t*   值(为NULL时表示动态长度)
 * \param data uint8_t*                     数据（按照TLV三元组存放的数据）
 * \param data_length size_t                数据长度。
 * \return size_t  长度所占长度（若为动态长度，包含末尾的两个00），0表示出错。
 *
 */
size_t hasn1_ber_value_set(const hasn1_ber_value_t *value,uint8_t *data,size_t data_length);

/** \brief 编码长度
 *
 * \param length const hasn1_ber_length_t*  长度(为NULL时表示动态长度)
 * \param data uint8_t*                     数据缓冲区，为NULL时仅返回所需长度
 * \param data_length size_t                数据缓冲区长度。
 * \return size_t 编码长度，0表示出错。
 *
 */
size_t hasn1_ber_encode_length(const hasn1_ber_length_t *length,uint8_t *data,size_t data_length);

/** \brief 编码BER元素(不处理递归，Constructed类型的内容需用户自行编码后传入)
 *
 * \param type const hasn1_ber_type_t*      类型
 * \param value const hasn1_ber_value_t*    值(为NULL时表示动态长度，此时不写入值)
 * \param data uint8_t*                     数据缓冲区，为NULL时仅返回所需长度
 * \param data_length size_t                数据缓冲区长度。
 * \return size_t 编码长度，0表示出错。
 *
 */
size_t hasn1_ber_encode(const hasn1_ber_type_t *type,const hasn1_ber_value_t *value,uint8_t *data,size_t data_length);


/** \brief 解析回调
 *
 * \param usr void*                             用户参数
 * \param depth size_t                          深度
 * \param index size_t                          当前层级的引索
 * \param type const hasn1_ber_type_t*          类型
 * \param value const hasn1_ber_value_t*        值
 *
 */
typedef void (*hasn1_ber_parse_callback_t)(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value);


/** \brief HASN.1解析
 *
 * \param callback hasn1_ber_parse_callback_t   回调
 * \param usr void*                             用户参数
 * \param depth size_t                          当前解析的层级，用户一般传0
 * \param data const uint8_t*                   数据（按照TLV三元组存放的数据）
 * \param data_length size_t                    数据长度。
 * \return bool 是否解析成功
 *
 */
bool hasn1_ber_parse(hasn1_ber_parse_callback_t callback,void *usr,size_t depth,const uint8_t *data,size_t data_length);

/** \brief ASN.1编码规则
 */
typedef enum
{
    HASN1_BER_ENCODING_DER                     = 0,    /**< 严格DER(规范BER子集) */
    HASN1_BER_ENCODING_BER                     = 1     /**< BER(允许非规范长度、不定长及非规范布尔等编码) */
}   hasn1_ber_encoding_t;

/** \brief 扩展解析/编码状态码
 */
typedef enum
{
    HASN1_BER_OK                                = 0,    /**< 成功 */
    HASN1_BER_ERROR_INVALID_ARGUMENT            = -1,   /**< 参数无效 */
    HASN1_BER_ERROR_TRUNCATED                   = -2,   /**< 数据截断或长度不足 */
    HASN1_BER_ERROR_MALFORMED                   = -3,   /**< ASN.1结构畸形 */
    HASN1_BER_ERROR_NONCANONICAL                = -4,   /**< 非规范DER编码 */
    HASN1_BER_ERROR_TRAILING_DATA               = -5,   /**< 存在尾随数据 */
    HASN1_BER_ERROR_TOO_LARGE                   = -6,   /**< 标签或长度超过表示上限 */
    HASN1_BER_ERROR_DEPTH_EXCEEDED              = -7,   /**< 递归深度超过上限 */
    HASN1_BER_ERROR_TOO_MANY_ELEMENTS           = -8,   /**< 元素数量超过上限 */
    HASN1_BER_ERROR_BUFFER_TOO_SMALL            = -9,   /**< 输出缓冲区容量不足 */
    HASN1_BER_ERROR_UNEXPECTED_TAG              = -10,  /**< 标签与期望类型不符 */
    HASN1_BER_ERROR_UNSUPPORTED                 = -11,  /**< 不支持对该编码形式进行规范化 */
    HASN1_BER_ERROR_ALLOCATION                  = -12   /**< 内存分配失败 */
}   hasn1_ber_status_t;

/** \brief 解析得到的完整TLV及原始数据切片
 *
 * raw/value指向输入缓冲区，不拥有数据所有权；normalize或encode不会修改输入。
 * 不定长编码时value_length不包含结尾的EOC字节，raw_length包含EOC。
 */
typedef struct
{
    hasn1_ber_type_t type;                      /**< 标签 */
    const uint8_t *raw;                         /**< 完整TLV起始地址 */
    size_t raw_length;                          /**< 完整TLV长度 */
    const uint8_t *value;                       /**< 值起始地址 */
    size_t value_length;                        /**< 值长度 */
    bool constructed;                           /**< 是否为构造类型 */
    bool indefinite;                            /**< 是否为BER不定长编码 */
    bool canonical_der;                         /**< 原始TLV是否为规范DER编码 */
}   hasn1_ber_tlv_t;

/** \brief BOOLEAN解析结果(保留原始TLV切片与解释后的值)
 */
typedef struct
{
    hasn1_ber_tlv_t tlv;                        /**< 原始TLV信息 */
    bool value;                                 /**< 布尔值 */
}   hasn1_ber_boolean_t;

/** \brief 拥有数据所有权的原始字节容器
 */
typedef struct
{
    uint8_t *data;                              /**< 原始字节副本 */
    size_t length;                              /**< 字节长度 */
}   hasn1_ber_raw_t;

/** \brief 获取扩展状态码说明
 */
const char *hasn1_ber_status_string(hasn1_ber_status_t status);

/** \brief 初始化原始字节容器
 */
void hasn1_ber_raw_init(hasn1_ber_raw_t *raw);

/** \brief 释放并清零原始字节容器
 */
void hasn1_ber_raw_free(hasn1_ber_raw_t *raw);

/** \brief 复制原始字节到拥有所有权的容器
 *
 * 失败时容器保持为空且不保留部分数据。
 *
 * \param raw hasn1_ber_raw_t* 目标容器(须已初始化或为零)
 * \param data const uint8_t* 原始字节
 * \param length size_t 字节长度(为0时清空容器)
 * \return hasn1_ber_status_t 状态
 */
hasn1_ber_status_t hasn1_ber_raw_copy(hasn1_ber_raw_t *raw,const uint8_t *data,size_t length);

/** \brief 解析起始位置的一个完整TLV并校验其编码
 *
 * DER模式严格校验标签、长度、布尔真值、整数最小编码、OID子标识、BIT STRING、
 * 构造/原始类型、SET顺序、递归深度及元素数量；BER模式接受非规范编码但
 * canonical_der会标记为false。允许其后存在未消费数据。
 *
 * \param tlv hasn1_ber_tlv_t* 输出TLV信息
 * \param data const uint8_t* 输入数据
 * \param data_length size_t 输入长度
 * \param encoding hasn1_ber_encoding_t 编码规则
 * \param consumed size_t* 输出已消费字节数，可为NULL
 * \return hasn1_ber_status_t 状态
 */
hasn1_ber_status_t hasn1_ber_tlv_get(hasn1_ber_tlv_t *tlv,const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding,size_t *consumed);

/** \brief 严格校验单个完整TLV(拒绝尾随数据)
 */
hasn1_ber_status_t hasn1_ber_tlv_validate(const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding);

/** \brief 由类型与原始值编码DER TLV(值透传)
 *
 * 标签按规范编码，长度使用最小定长编码；通用类型原始值按DER约束校验，
 * 构造类型的值须为规范DER元素序列，BOOLEAN非00/FF值返回NONCANONICAL。
 * output为NULL时仅计算所需长度；output不得与输入值缓冲区重叠，失败时不写入部分输出。
 *
 * \param type const hasn1_ber_type_t* 标签
 * \param value const uint8_t* 值字节
 * \param value_length size_t 值长度
 * \param output uint8_t* 输出缓冲区，可为NULL
 * \param output_capacity size_t 输出容量
 * \param output_length size_t* 输出长度
 * \return hasn1_ber_status_t 状态
 */
hasn1_ber_status_t hasn1_ber_tlv_encode(const hasn1_ber_type_t *type,const uint8_t *value,size_t value_length,uint8_t *output,size_t output_capacity,size_t *output_length);

/** \brief 将单个BER/DER TLV无模板重编码为规范DER
 *
 * 规范化标签、定长/不定长、布尔真值、整数最小符号编码并递归处理构造类型。
 * SET/SET OF子项按规范化DER编码的字典序校验，已排序时递归规范化子项并以最短长度输出；
 * 未排序的SET/SET OF返回UNSUPPORTED（不自动重排）。通用字符串构造形式返回UNSUPPORTED。
 * output为NULL时仅计算所需长度；output不得与输入缓冲区重叠，失败时不写入部分输出。
 * 容量不足时返回BUFFER_TOO_SMALL并在output_length输出所需长度。
 *
 * \param data const uint8_t* 输入完整TLV
 * \param data_length size_t 输入长度
 * \param output uint8_t* 输出缓冲区，可为NULL
 * \param output_capacity size_t 输出容量
 * \param output_length size_t* 输出长度
 * \param was_canonical bool* 输出输入是否已为规范DER，可为NULL
 * \return hasn1_ber_status_t 状态
 */
hasn1_ber_status_t hasn1_ber_tlv_normalize(const uint8_t *data,size_t data_length,uint8_t *output,size_t output_capacity,size_t *output_length,bool *was_canonical);

/** \brief 解析起始位置的一个BOOLEAN TLV
 *
 * DER模式仅接受00/FF；BER模式接受任意单字节值(非零为true)并保留原始TLV切片。
 * 允许BOOLEAN之后存在未消费数据。
 */
hasn1_ber_status_t hasn1_ber_boolean_get(hasn1_ber_boolean_t *boolean,const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding,size_t *consumed);

/** \brief 解析单个完整BOOLEAN TLV(拒绝尾随数据)
 */
hasn1_ber_status_t hasn1_ber_boolean_parse(hasn1_ber_boolean_t *boolean,const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding);

/** \brief 编码规范DER BOOLEAN(true=0xFF,false=0x00)
 *
 * output为NULL时仅计算所需长度；容量不足时不写入部分数据。
 */
hasn1_ber_status_t hasn1_ber_boolean_encode(bool value,uint8_t *output,size_t output_capacity,size_t *output_length);

/** \brief 由已保留的BOOLEAN结果重编码规范DER BOOLEAN
 */
hasn1_ber_status_t hasn1_ber_boolean_reencode(const hasn1_ber_boolean_t *boolean,uint8_t *output,size_t output_capacity,size_t *output_length);

/** \brief 解析并规范化BOOLEAN为规范DER
 *
 * DER模式拒绝非规范输入；BER模式将非规范真值规范化为0xFF。
 */
hasn1_ber_status_t hasn1_ber_boolean_normalize(const uint8_t *data,size_t data_length,hasn1_ber_encoding_t encoding,uint8_t *output,size_t output_capacity,size_t *output_length,bool *value);


#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HASN1_BER_H__
