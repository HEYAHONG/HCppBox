/***************************************************************
 * Name:      htls_ops.h
 * Purpose:   声明htls运维/审计/日志/遥测钩子接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_OPS_H__
#define __HTLS_OPS_H__
#include "../../hdefaults.h"
#include "htls_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 总开关，默认关闭；为0时全部钩子代码/字段/符号不编译 */
#ifndef HTLS_ENABLE_OPS_HOOKS
#define HTLS_ENABLE_OPS_HOOKS 0
#endif // HTLS_ENABLE_OPS_HOOKS
/** \brief 审计事件钩子开关，仅在总开关为1时生效 */
#ifndef HTLS_ENABLE_AUDIT_HOOK
#define HTLS_ENABLE_AUDIT_HOOK 0
#endif // HTLS_ENABLE_AUDIT_HOOK
/** \brief 日志事件钩子开关，仅在总开关为1时生效 */
#ifndef HTLS_ENABLE_LOG_HOOK
#define HTLS_ENABLE_LOG_HOOK 0
#endif // HTLS_ENABLE_LOG_HOOK
/** \brief 遥测计数钩子开关，仅在总开关为1时生效 */
#ifndef HTLS_ENABLE_TELEMETRY_HOOK
#define HTLS_ENABLE_TELEMETRY_HOOK 0
#endif // HTLS_ENABLE_TELEMETRY_HOOK
/** \brief 每上下文待分发审计/日志事件队列容量（仅启用构建使用） */
#ifndef HTLS_OPS_EVENT_QUEUE_CAPACITY
#define HTLS_OPS_EVENT_QUEUE_CAPACITY 32
#endif // HTLS_OPS_EVENT_QUEUE_CAPACITY

#if HTLS_ENABLE_OPS_HOOKS
#if HTLS_OPS_EVENT_QUEUE_CAPACITY < 1
#error "HTLS_OPS_EVENT_QUEUE_CAPACITY must be at least 1"
#endif

/** \brief 钩子回调表ABI版本 */
#define HTLS_OPS_ABI_VERSION 1U

/** \brief 运维钩子事件类型 */
typedef enum
{
    HTLS_OPS_EVENT_NONE = 0,
    HTLS_OPS_EVENT_HANDSHAKE_START = 1,
    HTLS_OPS_EVENT_HANDSHAKE_COMPLETE = 2,
    HTLS_OPS_EVENT_HANDSHAKE_FAILURE = 3,
    HTLS_OPS_EVENT_ALERT_SENT = 4,
    HTLS_OPS_EVENT_ALERT_RECEIVED = 5,
    HTLS_OPS_EVENT_CERTIFICATE_VERIFY_FAILURE = 6,
    HTLS_OPS_EVENT_CLIENT_CERTIFICATE = 7,
    HTLS_OPS_EVENT_POST_HANDSHAKE_AUTH = 8,
    HTLS_OPS_EVENT_SESSION_RESUMED = 9,
    HTLS_OPS_EVENT_SESSION_RESUMPTION_REJECTED = 10,
    HTLS_OPS_EVENT_SESSION_TICKET_ISSUED = 11,
    HTLS_OPS_EVENT_SESSION_TICKET_RECEIVED = 12,
    HTLS_OPS_EVENT_EARLY_DATA_ACCEPTED = 13,
    HTLS_OPS_EVENT_EARLY_DATA_REJECTED = 14,
    HTLS_OPS_EVENT_KEY_UPDATE = 15,
    HTLS_OPS_EVENT_CONNECTION_CLOSE = 16,
    HTLS_OPS_EVENT_CONNECTION_DESTROY = 17,
    HTLS_OPS_EVENT_ERROR = 18,
    HTLS_OPS_EVENT_HSM_ERROR = 19,
    HTLS_OPS_EVENT_TIMEOUT = 20,
    HTLS_OPS_EVENT_METRIC = 21
}   htls_ops_event_type_t;

/** \brief 运维钩子日志级别 */
typedef enum
{
    HTLS_OPS_LOG_DEBUG = 0,
    HTLS_OPS_LOG_INFO = 1,
    HTLS_OPS_LOG_NOTICE = 2,
    HTLS_OPS_LOG_WARN = 3,
    HTLS_OPS_LOG_ERROR = 4
}   htls_ops_log_level_t;

/** \brief 运维钩子原因/类别码 */
typedef enum
{
    HTLS_OPS_REASON_NONE = 0,
    HTLS_OPS_REASON_LOCAL = 1,
    HTLS_OPS_REASON_PEER = 2,
    HTLS_OPS_REASON_FATAL_ALERT = 3,
    HTLS_OPS_REASON_TIMEOUT = 4,
    HTLS_OPS_REASON_REPLAY = 5,
    HTLS_OPS_REASON_POLICY = 6,
    HTLS_OPS_REASON_VERIFY = 7,
    HTLS_OPS_REASON_EXPIRED = 8,
    HTLS_OPS_REASON_HOSTNAME_MISMATCH = 9,
    HTLS_OPS_REASON_UNKNOWN_CA = 10,
    HTLS_OPS_REASON_CERTIFICATE_REQUIRED = 11,
    HTLS_OPS_REASON_HSM = 12,
    HTLS_OPS_REASON_SHUTDOWN = 13,
    HTLS_OPS_REASON_IDLE_TIMEOUT = 14,
    HTLS_OPS_REASON_STATELESS_RESET = 15,
    HTLS_OPS_REASON_VERSION_NEGOTIATION = 16,
    HTLS_OPS_REASON_RENEGOTIATION = 17
}   htls_ops_reason_t;

/** \brief 运维钩子事件标志 */
#define HTLS_OPS_FLAG_RESUMED                  0x0001U
#define HTLS_OPS_FLAG_PSK                      0x0002U
#define HTLS_OPS_FLAG_PSK_KE                   0x0004U
#define HTLS_OPS_FLAG_EARLY_DATA_OFFERED       0x0008U
#define HTLS_OPS_FLAG_EARLY_DATA_ACCEPTED      0x0010U
#define HTLS_OPS_FLAG_RENEGOTIATION            0x0020U
#define HTLS_OPS_FLAG_CLIENT_CERTIFICATE       0x0040U
#define HTLS_OPS_FLAG_POST_HANDSHAKE_AUTH      0x0080U
#define HTLS_OPS_FLAG_DTLS                     0x0100U
#define HTLS_OPS_FLAG_QUIC                     0x0200U
#define HTLS_OPS_FLAG_HSM_PENDING              0x0400U
#define HTLS_OPS_FLAG_ALERT_FATAL              0x0800U
#define HTLS_OPS_FLAG_REQUEST_UPDATE           0x1000U

/** \brief 遥测指标ID；回调中的delta为该指标自上次分发后的增量 */
typedef enum
{
    HTLS_OPS_METRIC_HANDSHAKE_ATTEMPTS = 0,
    HTLS_OPS_METRIC_HANDSHAKE_SUCCESS,
    HTLS_OPS_METRIC_HANDSHAKE_FAILURE,
    HTLS_OPS_METRIC_BYTES_SENT,
    HTLS_OPS_METRIC_BYTES_RECEIVED,
    HTLS_OPS_METRIC_RECORDS_SENT,
    HTLS_OPS_METRIC_RECORDS_RECEIVED,
    HTLS_OPS_METRIC_MESSAGES_SENT,
    HTLS_OPS_METRIC_MESSAGES_RECEIVED,
    HTLS_OPS_METRIC_ALERTS_SENT,
    HTLS_OPS_METRIC_ALERTS_RECEIVED,
    HTLS_OPS_METRIC_SESSION_RESUMED,
    HTLS_OPS_METRIC_SESSION_RESUMPTION_REJECTED,
    HTLS_OPS_METRIC_EARLY_DATA_ACCEPTED,
    HTLS_OPS_METRIC_EARLY_DATA_REJECTED,
    HTLS_OPS_METRIC_KEY_UPDATES,
    HTLS_OPS_METRIC_CONNECTIONS_CLOSED,
    HTLS_OPS_METRIC_HSM_ERRORS,
    HTLS_OPS_METRIC_TIMEOUTS,
    HTLS_OPS_METRIC_COUNT
}   htls_ops_metric_t;

/** \brief 结构化运维事件（不含密钥/明文/证书内容等敏感数据） */
typedef struct htls_ops_event
{
    uint32_t struct_size;                   /**< sizeof(htls_ops_event_t) */
    uint16_t abi_version;                   /**< HTLS_OPS_ABI_VERSION */
    uint16_t type;                          /**< htls_ops_event_type_t */
    uint64_t timestamp_us;                  /**< 单调时钟时间戳（微秒） */
    uint16_t protocol_version;              /**< 协商或配置的协议版本（TLS/DTLS wire version） */
    uint8_t role;                           /**< htls_role_t */
    uint8_t severity;                       /**< htls_ops_log_level_t */
    uint32_t error_code;                    /**< htls_error_t/hhsm_error_t/QUIC错误码 */
    uint32_t reason_code;                   /**< htls_ops_reason_t或告警描述 */
    uint32_t event_code;                    /**< 日志事件码（默认等于type） */
    uint16_t cipher_suite;                  /**< 协商的密码套件 */
    uint16_t alert_level;                   /**< 告警级别（如适用） */
    uint16_t alert_description;             /**< 告警描述（如适用） */
    uint16_t flags;                         /**< HTLS_OPS_FLAG_* */
    uint64_t duration_us;                   /**< 握手等耗时（微秒） */
    uint64_t value;                         /**< 事件相关的非敏感数量/类别值 */
    uint32_t reserved;                      /**< 保留，必须为0 */
}   htls_ops_event_t;

/** \brief 审计回调，仅传递只读结构化安全元数据事件 */
typedef void (*htls_ops_audit_callback_t)(void *user_data,const htls_ops_event_t *event);

/** \brief 日志回调，message为按事件类型映射的静态说明 */
typedef void (*htls_ops_log_callback_t)(void *user_data,htls_ops_log_level_t level,uint32_t event_code,const char *message,const htls_ops_event_t *event);

/** \brief 遥测回调，传入指标ID与增量 */
typedef void (*htls_ops_telemetry_callback_t)(void *user_data,htls_ops_metric_t metric,uint64_t delta,const htls_ops_event_t *event);

/** \brief 运维钩子回调表（版本化，指针为借用语义） */
typedef struct htls_ops_hooks
{
    size_t struct_size;                     /**< 必须为sizeof(htls_ops_hooks_t) */
    uint32_t abi_version;                   /**< 必须为HTLS_OPS_ABI_VERSION */
    uint32_t reserved;                      /**< 保留，必须为0 */
#if HTLS_ENABLE_AUDIT_HOOK
    htls_ops_audit_callback_t audit_callback;
    void *audit_user_data;
#endif
#if HTLS_ENABLE_LOG_HOOK
    htls_ops_log_callback_t log_callback;
    void *log_user_data;
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    htls_ops_telemetry_callback_t telemetry_callback;
    void *telemetry_user_data;
#endif
}   htls_ops_hooks_t;

/** \brief 初始化钩子表为零并填充struct_size/abi_version */
void htls_ops_hooks_init(htls_ops_hooks_t *hooks);

/** \brief 检查钩子表版本/大小是否有效；NULL视为未配置并返回true */
bool htls_ops_hooks_valid(const htls_ops_hooks_t *hooks);

#endif // HTLS_ENABLE_OPS_HOOKS

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_OPS_H__
