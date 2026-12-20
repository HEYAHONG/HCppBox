/***************************************************************
 * Name:      htls_tls.h
 * Purpose:   声明htls接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_TLS_H__
#define __HTLS_TLS_H__
#include "htls_types.h"
#include "htls_tls_config.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 检查配置是否有效
 */
bool htls_tls_config_check(const htls_tls_config_t *config);

/** \brief 获取上下文大小
 */
size_t htls_context_size(void);

/** \brief 获取上下文对齐要求
 */
size_t htls_context_alignment(void);

/** \brief 根据配置获取上下文缓冲区大小
 *
 * \param config const htls_tls_config_t* 配置
 * \return size_t 所需缓冲区大小，配置为空返回0
 */
size_t htls_context_buffer_size(const htls_tls_config_t *config);

/** \brief 在用户缓冲区中初始化TLS上下文
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区大小
 * \param config const htls_tls_config_t* 配置
 * \return htls_context_t* 上下文，失败返回NULL
 */
htls_context_t *htls_context_init(void *buffer,size_t buffer_size,const htls_tls_config_t *config);

/** \brief 反初始化用户缓冲区中的TLS上下文
 *
 * 清零上下文，不释放缓冲区。
 */
void htls_context_deinit(htls_context_t *context);

/** \brief 创建TLS上下文
 *
 * 使用hmalloc分配，成功后需使用htls_context_free释放。
 *
 * \param config const htls_tls_config_t* 配置
 * \return htls_context_t* 上下文，失败返回NULL
 */
htls_context_t *htls_context_create(const htls_tls_config_t *config);

/** \brief 释放TLS上下文
 */
void htls_context_free(htls_context_t *context);

/** \brief 获取配置中的用户参数
 */
void *htls_context_get_io_usr(const htls_context_t *context);

/** \brief 获取上下文中的网络对象
 *
 * 可用于读取对端地址或主动关闭底层传输。
 */
htls_net_t *htls_context_get_net(htls_context_t *context);

/** \brief 获取最近一次错误
 */
htls_error_t htls_get_error(const htls_context_t *context);

/** \brief 获取错误码字符串
 *
 * \param error htls_error_t 错误码
 * \return const char* 错误字符串
 */
const char *htls_error_string(htls_error_t error);

/** \brief 获取最近一次HSM provider操作错误码
 *
 * 未配置HSM或尚无HSM调用时返回HHSM_OK；配置HSM后的失败返回具体HHSM错误码。
 */
hhsm_error_t htls_get_hsm_error(const htls_context_t *context);

/** \brief 获取最近错误队列
 *
 * 按从新到旧顺序填充errors，最多capacity条。队列容量为HTLS_ERROR_QUEUE_CAPACITY(8)。
 * 上下文API本身非线程安全；队列遵循同一模型，多线程共享上下文时由调用方串行化。
 *
 * \param context htls_context_t* 上下文
 * \param errors htls_error_t* 输出数组，可为NULL用于查询数量
 * \param capacity size_t 输出容量
 * \return size_t 实际写入条数(不含被截断的历史)
 */
size_t htls_get_error_history(const htls_context_t *context,htls_error_t *errors,size_t capacity);

/** \brief 清空错误队列
 *
 * 不清除htls_get_error()返回的最近错误码。
 */
void htls_clear_error_history(htls_context_t *context);

/** \brief 设置非阻塞I/O语义
 *
 * 启用后网络回调返回0时立即返回HTLS_WANT_READ/HTLS_WANT_WRITE。
 */
void htls_set_nonblocking(htls_context_t *context,bool nonblocking);

/** \brief 查询非阻塞I/O语义 */
bool htls_is_nonblocking(const htls_context_t *context);

/** \brief 执行TLS握手
 */
htls_result_t htls_connect(htls_context_t *context);

/** \brief 客户端发起TLS1.2安全重协商（RFC5746）
 *
 * 仅TLS1.2、非DTLS、AEAD套件、且首次握手已协商renegotiation_info时可用。
 * 调用后需继续调用htls_connect()/htls_read()驱动重协商握手。
 */
htls_result_t htls_renegotiate(htls_context_t *context);

/** \brief 查询ECH是否被接受（TLS1.3；服务端解密成功/客户端确认校验通过） */
bool htls_is_ech_accepted(const htls_context_t *context);

/** \brief 获取ECH reject时服务端返回的retry_configs（ECHConfigList原始编码）
 *
 * 返回指针由上下文持有，生命周期至上下文销毁；仅ECH被拒时有效。
 */
bool htls_ech_get_retry_configs(const htls_context_t *context,const uint8_t **retry_configs,size_t *retry_configs_length);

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

/** \brief 发送fatal告警并中止连接
 *
 * 发送指定description(RFC 5246/8446告警描述，如49 access_denied、80 internal_error)
 * 的fatal告警，写出并刷新待发送记录，然后将连接置为失败状态。返回HTLS_OK表示告警
 * 已完整写出；连接随后不可再读写或握手，htls_shutdown()返回错误且不发送close_notify。
 * 若写回调暂时不可写(返回0)，返回HTLS_WANT_WRITE，此时连接已处于失败状态且告警保留，
 * 可在可写后使用同一alert重试完成发送；重试不同alert或其他调用失败。close_notify(0)、
 * user_canceled(90)及无效描述被拒绝且不改变连接状态。握手开始前、握手过程中两次调用之间
 * 或握手完成后均可调用；QUIC连接不支持，返回HTLS_ERROR且htls_get_error()为
 * HTLS_ERROR_UNSUPPORTED。DTLS发送后停止重传定时器并清理待重传flight。成功或等待重试时
 * 若此前无错误码，htls_get_error()置为HTLS_ERROR_INVALID_STATE；写失败保留IO错误。
 *
 * \param context htls_context_t* 上下文
 * \param alert uint8_t 告警描述
 * \return htls_result_t 结果(HTLS_OK/HTLS_WANT_WRITE/HTLS_ERROR)
 */
htls_result_t htls_send_fatal_alert(htls_context_t *context,uint8_t alert);

/** \brief 获取协商的加密套件
 */
uint16_t htls_get_cipher_suite(const htls_context_t *context);

/** \brief 获取协商的协议版本
 */
uint16_t htls_get_version(const htls_context_t *context);

/** \brief 导出TLS 1.3密钥材料
 */
bool htls_export_keying_material(const htls_context_t *context,const char *label,const uint8_t *context_value,size_t context_length,uint8_t *output,size_t output_length);

/** \brief 发送TLS 1.3 KeyUpdate
 */
htls_result_t htls_key_update(htls_context_t *context,bool request_update);

/** \brief 获取协商的ALPN协议
 */
const char *htls_get_alpn_protocol(const htls_context_t *context);

/** \brief 获取服务器名称(SNI)
 */
const char *htls_get_server_name(const htls_context_t *context);

/** \brief 是否使用会话恢复
 */
bool htls_is_session_reused(const htls_context_t *context);

/** \brief 是否协商使用Extended Master Secret */
bool htls_is_extended_master_secret(const htls_context_t *context);

/** \brief 是否协商使用Encrypt-then-MAC */
bool htls_is_encrypt_then_mac(const htls_context_t *context);

/** \brief 获取对端SCT扩展数据，无则返回NULL */
const uint8_t *htls_get_signed_certificate_timestamp(const htls_context_t *context,size_t *length);

/** \brief 获取解析到的OCSP请求nonce，无则返回NULL */
const uint8_t *htls_get_ocsp_nonce(const htls_context_t *context,size_t *length);

/** \brief 请求TLS1.3后握手客户端认证
 *
 * 仅在服务器、TLS1.3、已连接且客户端声明post_handshake_auth时有效。
 * 成功后等待客户端 Certificate/CertificateVerify/Finished。
 *
 * \param context htls_context_t* 上下文
 * \return bool 是否成功发起
 */
bool htls_request_post_handshake_auth(htls_context_t *context);

/** \brief 发送TLS1.3 0-RTT早期数据
 *
 * 仅在客户端、TLS1.3、已发送ClientHello且获得有效恢复票据时可用。
 * 应在ServerHello到达前调用。
 *
 * \param context htls_context_t* 上下文
 * \param buffer const uint8_t* 数据
 * \param length size_t 长度
 * \param written_length size_t* 已写入长度
 * \return htls_result_t 结果
 */
htls_result_t htls_write_early_data(htls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length);

/** \brief 是否接受TLS1.3 0-RTT早期数据
 *
 * \param context htls_context_t* 上下文
 * \return bool 是否接受
 */
bool htls_is_early_data_accepted(const htls_context_t *context);

/** \brief 查询TLS1.3后握手客户端认证是否完成
 *
 * \param context htls_context_t* 上下文
 * \return bool 是否完成
 */
bool htls_is_post_handshake_auth_complete(const htls_context_t *context);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HTLS_TLS_H__
