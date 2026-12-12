/***************************************************************
 * Name:      hbase64.h
 * Purpose:   声明base64接口,参考RFC2045～RFC2049。
 * Author:    HYH (hyhsystem.cn)
 * Created:   2024-09-02
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HBASE64_H__
#define __HBASE64_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 解码
 *
 * \param value uint8_t* 解码数据缓冲区，当其为NULL时仅返回长度不做处理
 * \param value_length size_t 解码数据缓冲区长度
 * \param encoding const char* 待解码数据缓冲区，需要确保内容为标准base64编码，否则可能出错。
 * \param encoding_length size_t 待解码数据缓冲区长度，不含'\0' 字符
 * \return size_t 解码长度
 *
 */
size_t hbase64_decode(uint8_t *value,size_t value_length,const char *encoding,size_t encoding_length);

/** \brief 严格解码状态 */
typedef enum
{
    HBASE64_DECODE_STATUS_OK=0,         /**< 解码成功 */
    HBASE64_DECODE_STATUS_INVALID=1,    /**< 非法base64编码 */
    HBASE64_DECODE_STATUS_NO_SPACE=2    /**< 输出缓冲区容量不足 */
} hbase64_decode_status_t;

#define HBASE64_DECODE_FLAG_ALLOW_WHITESPACE 0x01u   /**< 允许空格、制表符、回车符与换行符 */
#define HBASE64_DECODE_FLAG_URL_SAFE         0x02u   /**< 使用base64url字母表（'-'与'_'） */

/** \brief 严格解码
 *
 * 仅接受合法字母表字符及末尾填充，拒绝非零尾随位、填充后的数据以及非法填充位置/数量。
 * 未填充输入在尾随位为零时同样接受。
 *
 * \param value uint8_t* 解码数据缓冲区，当其为NULL时仅返回所需长度不做处理
 * \param value_length size_t 解码数据缓冲区长度
 * \param encoding const char* 待解码数据缓冲区
 * \param encoding_length size_t 待解码数据缓冲区长度，不含'\0'字符
 * \param flags unsigned int HBASE64_DECODE_FLAG_* 标志组合
 * \param decoded_length size_t* 输出解码长度；容量不足时为所需长度，非法编码时为0
 * \return hbase64_decode_status_t 解码状态
 *
 */
hbase64_decode_status_t hbase64_decode_ex(uint8_t *value,size_t value_length,const char *encoding,size_t encoding_length,unsigned int flags,size_t *decoded_length);

/** \brief 编码
 *
 * \param encoding char* 编码数据缓冲区，当其为NULL时仅返回长度不做处理
 * \param encoding_length size_t 编码数据缓冲区长度
 * \param uint8_t*value const 待编码数据缓冲区
 * \param value_length size_t 待编码数据缓冲区长度
 * \return size_t 编码长度，注意：本函数不会添加'\0',也不会将'\0'计入长度。
 *
 */
size_t hbase64_encode(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length);

/** \brief 编码
 *
 * \param encoding char* 编码数据缓冲区，当其为NULL时仅返回所需长度（含'\0'）不做处理
 * \param encoding_length size_t 编码数据缓冲区长度，必须包含'\0'所需空间
 * \param uint8_t*value const 待编码数据缓冲区
 * \param value_length size_t 待编码数据缓冲区长度
 * \return size_t 编码长度(含'\0')，缓冲区不足时返回0且不写入数据
 *
 */
size_t hbase64_encode_with_null_terminator(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length);

/** \brief 获取base64编码字符串长度，通常用于解码
 *
 * \param encoding const char* base64编码字符串（以'\0'结尾的字符串）,回车符或者换行符也视为终止.
 * \return size_t base64编码字符串长度
 *
 */
size_t hbase64_get_encoding_length(const char *encoding);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HBASE64_H__

