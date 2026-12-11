/***************************************************************
 * Name:      hbase16.h
 * Purpose:   声明base16接口。
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-23
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HBASE16_H__
#define __HBASE16_H__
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
 * \param encoding const char* 待解码数据缓冲区，支持以空白分隔的字节对以及0x/0X前缀，非法字符或奇数个字符将导致解码失败。
 * \param encoding_length size_t 待解码数据缓冲区长度，不含'\0' 字符
 * \return size_t 解码长度，编码非法时返回0
 *
 */
size_t hbase16_decode(uint8_t *value,size_t value_length,const char *encoding,size_t encoding_length);

/** \brief 编码
 *
 * \param encoding char* 编码数据缓冲区，当其为NULL时仅返回长度不做处理
 * \param encoding_length size_t 编码数据缓冲区长度
 * \param uint8_t*value const 待编码数据缓冲区
 * \param value_length size_t 待编码数据缓冲区长度
 * \return size_t 编码长度，注意：本函数不会添加'\0',也不会将'\0'计入长度。
 *
 */
size_t hbase16_encode(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length);

/** \brief 编码
 *
 * \param encoding char* 编码数据缓冲区，当其为NULL时仅返回所需长度（含'\0'）不做处理
 * \param encoding_length size_t 编码数据缓冲区长度，必须包含'\0'所需空间
 * \param uint8_t*value const 待编码数据缓冲区
 * \param value_length size_t 待编码数据缓冲区长度
 * \return size_t 编码长度(含'\0')，缓冲区不足时返回0且不写入数据
 *
 */
size_t hbase16_encode_with_null_terminator(char *encoding,size_t encoding_length,const uint8_t*value,size_t value_length);



#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HBASE16_H__

