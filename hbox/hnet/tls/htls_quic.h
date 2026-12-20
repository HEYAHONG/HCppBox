/***************************************************************
 * Name:      htls_quic.h
 * Purpose:   声明htls QUIC传输基础接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_QUIC_H__
#define __HTLS_QUIC_H__
#include "htls_quic_config.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct htls_quic_context htls_quic_context_t;

#define HTLS_QUIC_VARINT_MAX                ((UINT64_C(1)<<62)-1)
#define HTLS_QUIC_MAX_ACK_RANGES            8

typedef enum
{
    HTLS_QUIC_PACKET_INITIAL=0,
    HTLS_QUIC_PACKET_ZERO_RTT,
    HTLS_QUIC_PACKET_HANDSHAKE,
    HTLS_QUIC_PACKET_RETRY,
    HTLS_QUIC_PACKET_VERSION_NEGOTIATION,
    HTLS_QUIC_PACKET_ONE_RTT
}   htls_quic_packet_type_t;

typedef enum
{
    HTLS_QUIC_PN_SPACE_INITIAL=0,
    HTLS_QUIC_PN_SPACE_HANDSHAKE,
    HTLS_QUIC_PN_SPACE_APPLICATION,
    HTLS_QUIC_PN_SPACE_COUNT
}   htls_quic_packet_number_space_t;

typedef enum
{
    HTLS_QUIC_STATE_IDLE=0,
    HTLS_QUIC_STATE_HANDSHAKE,
    HTLS_QUIC_STATE_CONNECTED,
    HTLS_QUIC_STATE_CLOSING,
    HTLS_QUIC_STATE_DRAINING,
    HTLS_QUIC_STATE_CLOSED
}   htls_quic_state_t;

typedef struct
{
    struct
    {
        unsigned long_header:1;                 /**< 是否长头 */
        unsigned key_phase:1;                   /**< 1-RTT密钥阶段 */
    } flags;
    union
    {
        uint8_t htls_quic_type;
        uint8_t type;                               /**< htls_quic_packet_type_t */
    };
    union
    {
        uint32_t htls_quic_version;
        uint32_t version;                           /**< 版本 */
    };
    uint8_t dcid[HTLS_QUIC_MAX_CID_LENGTH];     /**< 目的CID */
    size_t dcid_length;
    uint8_t scid[HTLS_QUIC_MAX_CID_LENGTH];     /**< 源CID */
    size_t scid_length;
    union
    {
        uint8_t htls_quic_token[HTLS_QUIC_MAX_TOKEN_LENGTH];
        uint8_t token[HTLS_QUIC_MAX_TOKEN_LENGTH];  /**< Initial/Retry token */
    };
    size_t token_length;
    uint8_t packet_number_length;               /**< 1..4 */
    uint64_t packet_number;                     /**< 截断后的包号 */
    size_t payload_length;                      /**< 负载长度 */
    size_t header_length;                       /**< 头部长度 */
    uint32_t supported_versions[8];             /**< 版本协商列表 */
    size_t supported_version_count;
}   htls_quic_packet_header_t;

typedef enum
{
    HTLS_QUIC_STREAM_IDLE=0,
    HTLS_QUIC_STREAM_OPEN,
    HTLS_QUIC_STREAM_SEND_CLOSED,
    HTLS_QUIC_STREAM_RECV_CLOSED,
    HTLS_QUIC_STREAM_CLOSED,
    HTLS_QUIC_STREAM_RESET
}   htls_quic_stream_state_t;

typedef struct
{
    struct
    {
        unsigned bidirectional:1;               /**< 是否双向 */
        unsigned local_initiated:1;             /**< 是否本端发起 */
        unsigned fin_sent:1;
        unsigned fin_received:1;
        unsigned reset_sent:1;
        unsigned reset_received:1;
    } flags;
    uint64_t stream_id;                         /**< 流ID */
    union
    {
        htls_quic_stream_state_t htls_quic_state;
        htls_quic_stream_state_t state;             /**< 生命周期状态 */
    };
    uint64_t send_offset;
    uint64_t recv_offset;
    uint64_t send_limit;
    uint64_t recv_limit;
    uint64_t reset_error_code;
}   htls_quic_stream_info_t;

#define HTLS_QUIC_MAX_STREAMS               16
#define HTLS_QUIC_CLOSED_HISTORY            16

/* RFC 9000 20.1 transport error codes */
#define HTLS_QUIC_ERROR_NO_ERROR                    0x00
#define HTLS_QUIC_ERROR_INTERNAL_ERROR              0x01
#define HTLS_QUIC_ERROR_CONNECTION_REFUSED          0x02
#define HTLS_QUIC_ERROR_FLOW_CONTROL_ERROR          0x03
#define HTLS_QUIC_ERROR_STREAM_LIMIT_ERROR          0x04
#define HTLS_QUIC_ERROR_STREAM_STATE_ERROR          0x05
#define HTLS_QUIC_ERROR_FINAL_SIZE_ERROR            0x06
#define HTLS_QUIC_ERROR_FRAME_ENCODING_ERROR        0x07
#define HTLS_QUIC_ERROR_TRANSPORT_PARAMETER_ERROR   0x08
#define HTLS_QUIC_ERROR_CONNECTION_ID_LIMIT_ERROR   0x09
#define HTLS_QUIC_ERROR_PROTOCOL_VIOLATION          0x0A
#define HTLS_QUIC_ERROR_INVALID_TOKEN               0x0B
#define HTLS_QUIC_ERROR_APPLICATION_ERROR           0x0C
#define HTLS_QUIC_ERROR_CRYPTO_BUFFER_EXCEEDED      0x0D

typedef struct
{
    union
    {
        uint64_t htls_quic_gap;
        uint64_t gap;
    };
    union
    {
        uint64_t htls_quic_length;
        uint64_t length;
    };
}   htls_quic_ack_range_t;

typedef enum
{
    HTLS_QUIC_FRAME_PADDING=0x00,
    HTLS_QUIC_FRAME_PING=0x01,
    HTLS_QUIC_FRAME_ACK=0x02,
    HTLS_QUIC_FRAME_ACK_ECN=0x03,
    HTLS_QUIC_FRAME_RESET_STREAM=0x04,
    HTLS_QUIC_FRAME_STOP_SENDING=0x05,
    HTLS_QUIC_FRAME_CRYPTO=0x06,
    HTLS_QUIC_FRAME_NEW_TOKEN=0x07,
    HTLS_QUIC_FRAME_STREAM=0x08,
    HTLS_QUIC_FRAME_MAX_DATA=0x10,
    HTLS_QUIC_FRAME_MAX_STREAM_DATA=0x11,
    HTLS_QUIC_FRAME_MAX_STREAMS_BIDI=0x12,
    HTLS_QUIC_FRAME_MAX_STREAMS_UNI=0x13,
    HTLS_QUIC_FRAME_DATA_BLOCKED=0x14,
    HTLS_QUIC_FRAME_STREAM_DATA_BLOCKED=0x15,
    HTLS_QUIC_FRAME_STREAMS_BLOCKED_BIDI=0x16,
    HTLS_QUIC_FRAME_STREAMS_BLOCKED_UNI=0x17,
    HTLS_QUIC_FRAME_NEW_CONNECTION_ID=0x18,
    HTLS_QUIC_FRAME_RETIRE_CONNECTION_ID=0x19,
    HTLS_QUIC_FRAME_PATH_CHALLENGE=0x1a,
    HTLS_QUIC_FRAME_PATH_RESPONSE=0x1b,
    HTLS_QUIC_FRAME_CONNECTION_CLOSE=0x1c,
    HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP=0x1d,
    HTLS_QUIC_FRAME_HANDSHAKE_DONE=0x1e
}   htls_quic_frame_type_t;

typedef struct
{
    union
    {
        uint8_t htls_quic_type;
        uint8_t type;                               /**< 线上帧类型 */
    };
    union
    {
        struct
        {
            union
            {
                uint64_t htls_quic_length;
                uint64_t length;                    /**< 连续PADDING字节数 */
            };
        } padding;
        struct
        {
            uint64_t largest_acked;
            uint64_t ack_delay;
            uint64_t first_range;
            size_t range_count;
            union
            {
                htls_quic_ack_range_t htls_quic_ranges[HTLS_QUIC_MAX_ACK_RANGES];
                htls_quic_ack_range_t ranges[HTLS_QUIC_MAX_ACK_RANGES];
            };
            union
            {
                uint64_t htls_quic_ect0;
                uint64_t ect0;
            };
            union
            {
                uint64_t htls_quic_ect1;
                uint64_t ect1;
            };
            union
            {
                uint64_t htls_quic_ce;
                uint64_t ce;
            };
        } ack;
        struct
        {
            uint64_t stream_id;
            union
            {
                uint64_t htls_quic_offset;
                uint64_t offset;
            };
            union
            {
                const uint8_t *htls_quic_data;
                const uint8_t *data;
            };
            union
            {
                size_t htls_quic_length;
                size_t length;
            };
            struct
            {
                unsigned fin:1;
            } flags;
        } stream;
        struct
        {
            union
            {
                uint64_t htls_quic_offset;
                uint64_t offset;
            };
            union
            {
                const uint8_t *htls_quic_data;
                const uint8_t *data;
            };
            union
            {
                size_t htls_quic_length;
                size_t length;
            };
        } crypto;
        struct
        {
            uint64_t stream_id;
            uint64_t error_code;
            uint64_t final_size;
        } reset_stream;
        struct
        {
            uint64_t stream_id;
            uint64_t error_code;
        } stop_sending;
        struct
        {
            union
            {
                const uint8_t *htls_quic_token;
                const uint8_t *token;
            };
            union
            {
                size_t htls_quic_length;
                size_t length;
            };
        } new_token;
        struct
        {
            union
            {
                uint64_t htls_quic_maximum;
                uint64_t maximum;
            };
        } max_data;
        struct
        {
            uint64_t stream_id;
            union
            {
                uint64_t htls_quic_maximum;
                uint64_t maximum;
            };
        } max_stream_data;
        struct
        {
            union
            {
                uint64_t htls_quic_maximum;
                uint64_t maximum;
            };
        } max_streams;
        struct
        {
            union
            {
                uint64_t htls_quic_sequence;
                uint64_t sequence;
            };
            uint64_t retire_prior_to;
            uint8_t cid[HTLS_QUIC_MAX_CID_LENGTH];
            size_t cid_length;
            uint8_t reset_token[16];
        } new_connection_id;
        struct
        {
            union
            {
                uint64_t htls_quic_sequence;
                uint64_t sequence;
            };
        } retire_connection_id;
        struct
        {
            union
            {
                uint8_t htls_quic_data[8];
                uint8_t data[8];
            };
        } path_challenge;
        struct
        {
            uint64_t error_code;
            uint64_t frame_type;
            union
            {
                const uint8_t *htls_quic_reason;
                const uint8_t *reason;
            };
            size_t reason_length;
        } connection_close;
    } u;
}   htls_quic_frame_t;

/** \brief QUIC varint长度 */
size_t htls_quic_varint_size(uint64_t value);

/** \brief 编码QUIC varint */
bool htls_quic_varint_encode(uint8_t *output,size_t capacity,uint64_t value,size_t *written);

/** \brief 解码QUIC varint */
bool htls_quic_varint_decode(const uint8_t *data,size_t length,uint64_t *value,size_t *consumed);

/** \brief 编码包号（截断） */
bool htls_quic_packet_number_encode(uint64_t packet_number,uint8_t packet_number_length,uint8_t *output,size_t capacity,size_t *written);

/** \brief 还原包号 */
uint64_t htls_quic_packet_number_decode(uint64_t largest_received,uint64_t truncated,uint8_t packet_number_length);

/** \brief 编码包头上（不含负载） */
bool htls_quic_packet_header_encode(uint8_t *output,size_t capacity,const htls_quic_packet_header_t *header,size_t *written);

/** \brief 解码包头
 *
 * \param data const uint8_t* 数据
 * \param length size_t 数据长度
 * \param short_dcid_length size_t 短头目的CID长度（本端CID长度）
 * \param header htls_quic_packet_header_t* 解析结果
 */
bool htls_quic_packet_header_decode(const uint8_t *data,size_t length,size_t short_dcid_length,htls_quic_packet_header_t *header);

/** \brief 编码帧 */
bool htls_quic_frame_encode(uint8_t *output,size_t capacity,const htls_quic_frame_t *frame,size_t *written);

/** \brief 解码帧 */
bool htls_quic_frame_decode(const uint8_t *data,size_t length,htls_quic_frame_t *frame,size_t *consumed);

/** \brief QUIC上下文大小 */
size_t htls_quic_context_size(void);

/** \brief 按配置计算QUIC上下文缓冲区大小 */
size_t htls_quic_context_buffer_size(const htls_quic_config_t *config);

/** \brief 在用户缓冲区初始化QUIC上下文 */
htls_quic_context_t *htls_quic_context_init(void *buffer,size_t buffer_size,const htls_quic_config_t *config);

/** \brief 创建QUIC上下文 */
htls_quic_context_t *htls_quic_context_create(const htls_quic_config_t *config);

/** \brief 反初始化QUIC上下文 */
void htls_quic_context_deinit(htls_quic_context_t *context);

/** \brief 释放QUIC上下文 */
void htls_quic_context_free(htls_quic_context_t *context);

/** \brief 驱动连接/握手/重传 */
htls_result_t htls_quic_connect(htls_quic_context_t *context);

/** \brief 读取应用数据 */
htls_result_t htls_quic_read(htls_quic_context_t *context,uint8_t *buffer,size_t length,size_t *read_length);

/** \brief 写入应用数据 */
htls_result_t htls_quic_write(htls_quic_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length);

/** \brief 打开QUIC流
 *
 * \param context htls_quic_context_t* 上下文
 * \param bidirectional bool 是否双向
 * \param stream_id uint64_t* 返回流ID
 * \return htls_result_t 结果
 */
htls_result_t htls_quic_stream_open(htls_quic_context_t *context,bool bidirectional,uint64_t *stream_id);

/** \brief 写入QUIC流 */
htls_result_t htls_quic_stream_write(htls_quic_context_t *context,uint64_t stream_id,const uint8_t *buffer,size_t length,bool fin,size_t *written_length);

/** \brief 读取QUIC流 */
htls_result_t htls_quic_stream_read(htls_quic_context_t *context,uint64_t stream_id,uint8_t *buffer,size_t length,size_t *read_length,bool *fin);

/** \brief 重置QUIC流发送方向（RESET_STREAM） */
htls_result_t htls_quic_stream_reset(htls_quic_context_t *context,uint64_t stream_id,uint64_t error_code);

/** \brief 请求对端停止发送（STOP_SENDING） */
htls_result_t htls_quic_stream_stop_sending(htls_quic_context_t *context,uint64_t stream_id,uint64_t error_code);

/** \brief 获取流信息 */
bool htls_quic_stream_get_info(const htls_quic_context_t *context,uint64_t stream_id,htls_quic_stream_info_t *info);

/** \brief 获取连接级发送/接收流控信息 */
bool htls_quic_get_flow_control(const htls_quic_context_t *context,uint64_t *send_limit,uint64_t *send_used,uint64_t *recv_limit,uint64_t *recv_used);

/** \brief QUIC丢包恢复与拥塞控制统计 */
typedef struct
{
    struct
    {
        unsigned rtt_initialized:1;             /**< 是否已有RTT样本 */
    } flags;
    uint64_t latest_rtt_us;                     /**< 最新RTT（微秒） */
    uint64_t smoothed_rtt_us;                   /**< 平滑RTT（微秒） */
    uint64_t rttvar_us;                         /**< RTT方差（微秒） */
    uint64_t min_rtt_us;                        /**< 最小RTT（微秒） */
    uint64_t pto_us;                            /**< 当前PTO（微秒） */
    uint64_t congestion_window;                 /**< 拥塞窗口（字节） */
    union
    {
        uint64_t htls_quic_ssthresh;
        uint64_t ssthresh;                          /**< 慢启动阈值（字节） */
    };
    uint64_t bytes_in_flight;                   /**< 在途字节 */
    uint64_t pacing_interval_us;                /**< 当前pacing间隔（微秒） */
    uint64_t pto_count;                         /**< 连续PTO次数 */
    uint64_t lost_packets;                      /**< 检测到的丢包数 */
    uint64_t retransmitted_packets;             /**< 重传包数 */
    uint64_t acked_packets;                     /**< 已确认包数 */
}   htls_quic_recovery_stats_t;

/** \brief 获取丢包恢复与拥塞控制统计 */
bool htls_quic_get_recovery_stats(const htls_quic_context_t *context,htls_quic_recovery_stats_t *stats);

/** \brief 处理QUIC定时器（ACK延迟、丢包检测、PTO） */
htls_result_t htls_quic_check_timers(htls_quic_context_t *context);

/** \brief QUIC连接管理统计 */
typedef struct
{
    struct
    {
        unsigned retry_sent:1;                  /**< 本端发送过Retry */
        unsigned retry_received:1;              /**< 本端收到过Retry */
        unsigned version_negotiation_sent:1;    /**< 本端发送过版本协商 */
        unsigned version_negotiation_received:1;/**< 本端收到版本协商 */
        unsigned preferred_address_present:1;   /**< 对端是否提供首选地址 */
        unsigned path_validated:1;              /**< 当前路径是否验证通过 */
        unsigned migration_pending:1;           /**< 是否正在迁移 */
        unsigned migration_failed:1;            /**< 迁移是否失败 */
        unsigned stateless_reset_received:1;    /**< 是否收到无状态重置 */
        unsigned close_received:1;              /**< 是否收到连接关闭 */
        unsigned idle_timeout:1;                /**< 是否空闲超时 */
    } flags;
    uint32_t negotiated_version;                /**< 当前版本 */
    uint64_t retry_count;                       /**< Retry次数 */
    uint64_t version_negotiation_count;         /**< 版本协商次数 */
    uint64_t path_challenge_count;              /**< PATH_CHALLENGE计数 */
    uint64_t path_response_count;               /**< PATH_RESPONSE计数 */
    uint64_t close_error_code;                  /**< 关闭错误码 */
    size_t peer_connection_id_count;            /**< 对端连接ID数量 */
}   htls_quic_connection_stats_t;

/** \brief 获取连接管理统计 */
bool htls_quic_get_connection_stats(const htls_quic_context_t *context,htls_quic_connection_stats_t *stats);

/** \brief 获取对端首选地址 */
bool htls_quic_get_preferred_address(const htls_quic_context_t *context,uint8_t ipv4[4],uint16_t *port,const uint8_t **cid,size_t *length);

/** \brief 设置QUIC IO（用于路径切换） */
void htls_quic_set_io(htls_quic_context_t *context,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr);

/** \brief 迁移到新路径（设置新IO并发送PATH_CHALLENGE） */
htls_result_t htls_quic_migrate(htls_quic_context_t *context,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr);

/** \brief 当前路径是否验证通过 */
bool htls_quic_is_path_validated(const htls_quic_context_t *context);

/** \brief 签发新的连接ID（发送NEW_CONNECTION_ID） */
htls_result_t htls_quic_issue_connection_id(htls_quic_context_t *context,uint64_t sequence);

/** \brief 获取对端首个无状态重置token */
bool htls_quic_get_peer_stateless_reset_token(const htls_quic_context_t *context,uint8_t token[16]);

/** \brief 以错误码关闭连接 */
htls_result_t htls_quic_close(htls_quic_context_t *context,uint64_t error_code,const char *reason);

/** \brief 关闭连接 */
htls_result_t htls_quic_shutdown(htls_quic_context_t *context);

/** \brief 获取连接状态 */
htls_quic_state_t htls_quic_get_state(const htls_quic_context_t *context);

/** \brief 是否已连接 */
bool htls_quic_is_connected(const htls_quic_context_t *context);

/** \brief 获取最近一次HSM provider操作错误码 */
hhsm_error_t htls_quic_get_hsm_error(const htls_quic_context_t *context);

/** \brief 设置非阻塞I/O（同步到底层QUIC TLS上下文） */
void htls_quic_set_nonblocking(htls_quic_context_t *context,bool nonblocking);

/** \brief 获取非阻塞I/O标志 */
bool htls_quic_is_nonblocking(const htls_quic_context_t *context);

/** \brief 设置空闲超时（运行期） */
void htls_quic_set_idle_timeout(htls_quic_context_t *context,uint32_t idle_timeout_ms);

/** \brief 获取最近一次空闲超时截止时间（毫秒） */
uint64_t htls_quic_get_idle_deadline(const htls_quic_context_t *context);

/** \brief 获取本端CID */
bool htls_quic_get_source_connection_id(const htls_quic_context_t *context,const uint8_t **cid,size_t *length);

/** \brief 获取对端CID */
bool htls_quic_get_destination_connection_id(const htls_quic_context_t *context,const uint8_t **cid,size_t *length);

/** \brief 获取对端QUIC transport parameters */
bool htls_quic_get_peer_transport_parameters(const htls_quic_context_t *context,const uint8_t **parameters,size_t *length);

/** \brief 获取协商ALPN */
const char *htls_quic_get_alpn(const htls_quic_context_t *context);

/** \brief 是否接受0-RTT */
bool htls_quic_is_early_data_accepted(const htls_quic_context_t *context);

/** \brief 发送0-RTT应用数据；握手完成后未确认的0-RTT数据会自动用1-RTT重传 */
htls_result_t htls_quic_write_early_data(htls_quic_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length);

/** \brief 触发QUIC KeyUpdate（通过TLS1.3 KeyUpdate） */
htls_result_t htls_quic_key_update(htls_quic_context_t *context,bool request_update);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_QUIC_H__
