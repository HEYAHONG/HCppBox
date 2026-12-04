/***************************************************************
 * Name:      htls.h
 * Purpose:   声明htls接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_H__
#define __HTLS_H__
#include "htls_types.h"
#include "htls_config.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 检查配置是否有效
 */
bool htls_config_check(const htls_config_t *config);

/** \brief 获取上下文大小
 */
size_t htls_context_size(void);

/** \brief 获取上下文对齐要求
 */
size_t htls_context_alignment(void);

/** \brief 根据配置获取上下文缓冲区大小
 *
 * \param config const htls_config_t* 配置
 * \return size_t 所需缓冲区大小，配置为空返回0
 */
size_t htls_context_buffer_size(const htls_config_t *config);

/** \brief 在用户缓冲区中初始化TLS上下文
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区大小
 * \param config const htls_config_t* 配置
 * \return htls_context_t* 上下文，失败返回NULL
 */
htls_context_t *htls_context_init(void *buffer,size_t buffer_size,const htls_config_t *config);

/** \brief 反初始化用户缓冲区中的TLS上下文
 *
 * 清零上下文，不释放缓冲区。
 */
void htls_context_deinit(htls_context_t *context);

/** \brief 创建TLS上下文
 *
 * 使用hmalloc分配，成功后需使用htls_context_free释放。
 *
 * \param config const htls_config_t* 配置
 * \return htls_context_t* 上下文，失败返回NULL
 */
htls_context_t *htls_context_create(const htls_config_t *config);

/** \brief 释放TLS上下文
 */
void htls_context_free(htls_context_t *context);

/** \brief 获取配置中的用户参数
 */
void *htls_context_get_io_usr(const htls_context_t *context);

/** \brief 获取最近一次错误
 */
htls_error_t htls_get_error(const htls_context_t *context);

/** \brief 执行TLS握手
 */
htls_result_t htls_connect(htls_context_t *context);

/** \brief 读取应用数据
 *
 * \param read_length size_t* 实际读取长度
 */
htls_result_t htls_read(htls_context_t *context,uint8_t *buffer,size_t length,size_t *read_length);

/** \brief 写入应用数据
 *
 * \param written_length size_t* 实际写入(含已排队)长度
 */
htls_result_t htls_write(htls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length);

/** \brief 关闭TLS连接
 */
htls_result_t htls_shutdown(htls_context_t *context);

/** \brief 获取协商的加密套件
 */
uint16_t htls_get_cipher_suite(const htls_context_t *context);

/** \brief 获取协商的ALPN协议
 */
const char *htls_get_alpn_protocol(const htls_context_t *context);

/** \brief 获取服务器名称(SNI)
 */
const char *htls_get_server_name(const htls_context_t *context);

/** \brief 是否使用会话恢复
 */
bool htls_is_session_reused(const htls_context_t *context);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_H__
