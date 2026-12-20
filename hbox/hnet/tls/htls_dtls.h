/***************************************************************
 * Name:      htls_dtls.h
 * Purpose:   声明htls DTLS基础接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_DTLS_H__
#define __HTLS_DTLS_H__
#include "htls_dtls_config.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct htls_dtls_context htls_dtls_context_t;

#define HTLS_DTLS_RECORD_HEADER_LENGTH      13
#define HTLS_DTLS_HANDSHAKE_HEADER_LENGTH   12

typedef struct
{
    union
    {
        uint8_t htls_dtls_type;
        uint8_t type;                           /**< 内容类型 */
    };
    union
    {
        uint16_t htls_dtls_version;
        uint16_t version;                       /**< 记录版本 */
    };
    union
    {
        uint16_t htls_dtls_epoch;
        uint16_t epoch;                         /**< epoch */
    };
    union
    {
        uint64_t htls_dtls_sequence;
        uint64_t sequence;                      /**< 48位记录序号 */
    };
    union
    {
        uint16_t htls_dtls_length;
        uint16_t length;                        /**< 负载长度 */
    };
}   htls_dtls_record_header_t;

typedef struct
{
    union
    {
        uint8_t htls_dtls_type;
        uint8_t type;                           /**< 握手类型 */
    };
    union
    {
        uint32_t htls_dtls_length;
        uint32_t length;                        /**< 完整握手消息长度 */
    };
    uint16_t message_seq;                   /**< 消息序号 */
    uint32_t fragment_offset;               /**< 分片偏移 */
    uint32_t fragment_length;               /**< 分片长度 */
}   htls_dtls_handshake_header_t;

#define HTLS_DTLS13_CONTENT_ACK             26

typedef struct
{
    union
    {
        uint16_t htls_dtls_epoch;
        uint16_t epoch;                         /**< 记录epoch低2位 */
    };
    union
    {
        uint64_t htls_dtls_sequence;
        uint64_t sequence;                      /**< 线上序列号（8或16位） */
    };
    const uint8_t *connection_id;           /**< 连接ID指针 */
    size_t connection_id_length;            /**< 连接ID长度 */
    bool has_sequence16;                    /**< 序列号为16位 */
    bool has_length;                        /**< 存在长度字段 */
    union
    {
        size_t htls_dtls_length;
        size_t length;                          /**< 加密记录长度 */
    };
    size_t header_length;                   /**< 头长度 */
}   htls_dtls13_record_header_t;

/** \brief 解析DTLS记录头 */
bool htls_dtls_record_header_parse(const uint8_t *data,size_t length,htls_dtls_record_header_t *header);

/** \brief 构造DTLS记录头 */
bool htls_dtls_record_header_build(uint8_t *output,size_t capacity,const htls_dtls_record_header_t *header,size_t *written);

/** \brief 解析DTLS握手头 */
bool htls_dtls_handshake_header_parse(const uint8_t *data,size_t length,htls_dtls_handshake_header_t *header);

/** \brief 构造DTLS握手头 */
bool htls_dtls_handshake_header_build(uint8_t *output,size_t capacity,const htls_dtls_handshake_header_t *header,size_t *written);

/** \brief 解析DTLS1.3统一记录头
 *
 * \param data const uint8_t* 数据
 * \param length size_t 可用长度
 * \param connection_id const uint8_t* 期望的连接ID（C位为1时使用）
 * \param connection_id_length size_t 连接ID长度
 * \param header htls_dtls13_record_header_t* 解析结果
 * \return bool 是否成功
 */
bool htls_dtls13_record_header_parse(const uint8_t *data,size_t length,const uint8_t *connection_id,size_t connection_id_length,htls_dtls13_record_header_t *header);

/** \brief 构造DTLS1.3统一记录头
 *
 * \param output uint8_t* 输出
 * \param capacity size_t 容量
 * \param epoch uint16_t epoch
 * \param sequence uint64_t 序列号
 * \param connection_id const uint8_t* 连接ID
 * \param connection_id_length size_t 连接ID长度
 * \param payload_length size_t 加密记录长度
 * \param include_length bool 是否包含长度字段
 * \param written size_t* 已写入长度
 * \return bool 是否成功
 */
bool htls_dtls13_record_header_build(uint8_t *output,size_t capacity,uint16_t epoch,uint64_t sequence,const uint8_t *connection_id,size_t connection_id_length,size_t payload_length,bool include_length,size_t *written);

/** \brief 编码明文DTLS记录 */
bool htls_dtls_record_encode(uint8_t *output,size_t capacity,uint16_t version,uint16_t epoch,uint64_t sequence,uint8_t type,const uint8_t *payload,size_t payload_length,size_t *written);

/** \brief 解码DTLS记录（返回负载指针与已消费长度） */
bool htls_dtls_record_decode(const uint8_t *data,size_t length,htls_dtls_record_header_t *header,const uint8_t **payload,size_t *payload_length,size_t *consumed);

/** \brief 编码单个未分片DTLS握手消息 */
bool htls_dtls_handshake_encode(uint8_t *output,size_t capacity,uint8_t type,uint16_t message_seq,const uint8_t *body,size_t body_length,size_t *written);

/** \brief 解码单个未分片DTLS握手消息 */
bool htls_dtls_handshake_decode(const uint8_t *data,size_t length,htls_dtls_handshake_header_t *header,const uint8_t **body,size_t *body_length,size_t *consumed);

/** \brief 检查DTLS配置是否有效 */
bool htls_dtls_config_check(const htls_dtls_config_t *config);

/** \brief DTLS上下文核心大小 */
size_t htls_dtls_context_size(void);

/** \brief 按配置计算DTLS上下文缓冲区大小 */
size_t htls_dtls_context_buffer_size(const htls_dtls_config_t *config);

/** \brief 在用户缓冲区初始化DTLS上下文 */
htls_dtls_context_t *htls_dtls_context_init(void *buffer,size_t buffer_size,const htls_dtls_config_t *config);

/** \brief 创建DTLS上下文 */
htls_dtls_context_t *htls_dtls_context_create(const htls_dtls_config_t *config);

/** \brief 反初始化DTLS上下文 */
void htls_dtls_context_deinit(htls_dtls_context_t *context);

/** \brief 释放DTLS上下文 */
void htls_dtls_context_free(htls_dtls_context_t *context);

/** \brief 设置非阻塞I/O语义 */
void htls_dtls_set_nonblocking(htls_dtls_context_t *context,bool nonblocking);

/** \brief 查询非阻塞I/O语义 */
bool htls_dtls_is_nonblocking(const htls_dtls_context_t *context);

/** \brief DTLS连接/继续握手 */
htls_result_t htls_dtls_connect(htls_dtls_context_t *context);

/** \brief 显式驱动重传定时器
 *
 * 返回HTLS_WANT_WRITE表示需要可写后继续调用；connect/read内原有检查不变。
 */
htls_result_t htls_dtls_check_timers(htls_dtls_context_t *context);

/** \brief DTLS读取 */
htls_result_t htls_dtls_read(htls_dtls_context_t *context,uint8_t *buffer,size_t length,size_t *read_length);

/** \brief DTLS写入 */
htls_result_t htls_dtls_write(htls_dtls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length);

/** \brief DTLS关闭 */
htls_result_t htls_dtls_shutdown(htls_dtls_context_t *context);

/** \brief 获取DTLS协商版本 */
uint16_t htls_dtls_get_version(const htls_dtls_context_t *context);

/** \brief 是否已连接 */
bool htls_dtls_is_connected(const htls_dtls_context_t *context);

/** \brief 获取底层TLS上下文（内部使用） */
htls_context_t *htls_dtls_get_tls_context(htls_dtls_context_t *context);

/** \brief 获取最近一次HSM provider操作错误码 */
hhsm_error_t htls_dtls_get_hsm_error(const htls_dtls_context_t *context);

/** \brief 请求对端提供新的连接ID（DTLS1.3） */
htls_result_t htls_dtls13_request_connection_id(htls_dtls_context_t *context,uint8_t num_cids);

/** \brief 获取当前发送使用的连接ID（DTLS1.3） */
bool htls_dtls13_get_peer_connection_id(const htls_dtls_context_t *context,const uint8_t **connection_id,size_t *connection_id_length);

/** \brief 获取协商的DTLS-SRTP保护配置
 *
 * 未协商SRTP时返回0。
 */
uint16_t htls_dtls_get_srtp_profile(const htls_dtls_context_t *context);

/** \brief 获取协商的DTLS-SRTP MKI
 *
 * 仅在已协商SRTP时返回true；MKI可能为空（长度0）。
 * 返回的指针由上下文持有，生命周期至上下文销毁。
 */
bool htls_dtls_get_srtp_mki(const htls_dtls_context_t *context,const uint8_t **mki,size_t *mki_length);

/** \brief 查询保护配置所需的SRTP keying material长度
 *
 * 返回2*(master_key_length+master_salt_length)，不支持的配置返回0。
 */
size_t htls_dtls_srtp_keying_material_length(uint16_t profile);

/** \brief 导出DTLS-SRTP keying material（RFC5764 EXTRACTOR-dtls_srtp）
 *
 * 仅在接受SRTP且握手完成后可用。output_length必须等于
 * 当前协商配置对应的htls_dtls_srtp_keying_material_length返回值。
 */
bool htls_dtls_export_srtp_keying_material(const htls_dtls_context_t *context,uint8_t *output,size_t output_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_DTLS_H__
