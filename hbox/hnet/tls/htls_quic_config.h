/***************************************************************
 * Name:      htls_quic_config.h
 * Purpose:   声明htls QUIC配置
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_QUIC_CONFIG_H__
#define __HTLS_QUIC_CONFIG_H__
#include "../../hdefaults.h"
#include "htls_tls_config.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HTLS_QUIC_MAX_CID_LENGTH            20
#define HTLS_QUIC_MAX_TOKEN_LENGTH          256
#define HTLS_QUIC_STREAM_BUFFER_SIZE        512
#ifndef HTLS_QUIC_STREAM_BUFFER_MAX
#define HTLS_QUIC_STREAM_BUFFER_MAX         (1024*1024)
#endif
#ifndef HTLS_QUIC_MAX_STREAM_TABLE
#define HTLS_QUIC_MAX_STREAM_TABLE          64
#endif
#ifndef HTLS_QUIC_ABSOLUTE_MAX_STREAM_TABLE
#define HTLS_QUIC_ABSOLUTE_MAX_STREAM_TABLE 4096
#endif
#ifndef HTLS_QUIC_LOCAL_STREAM_RESERVE
#define HTLS_QUIC_LOCAL_STREAM_RESERVE      8
#endif
#define HTLS_QUIC_DEFAULT_MAX_DATAGRAM_SIZE 1200
/* 接收缓冲固定2048字节；config_check据此收敛可通告的max_udp_payload_size。 */
#define HTLS_QUIC_MIN_DATAGRAM_SIZE         1200
#define HTLS_QUIC_MAX_DATAGRAM_SIZE         2048
#define HTLS_QUIC_DEFAULT_IDLE_TIMEOUT_MS   30000

/** \brief QUIC profile */
typedef enum
{
    HTLS_QUIC_PROFILE_DEFAULT = 0,          /**< 默认：TLS1.3，标准流控/超时 */
    HTLS_QUIC_PROFILE_MIN     = 1,          /**< 最小：关闭0-RTT/CID轮换/迁移，小流控 */
    HTLS_QUIC_PROFILE_FULL    = 2           /**< 全功能：TLS1.3 + 0-RTT + 大流控 */
}   htls_quic_profile_t;

typedef struct
{
    union
    {
        htls_tls_config_t htls_quic_tls;        /**< 底层TLS1.3配置 */
        htls_tls_config_t tls;                  /**< 兼容旧名称 */
    };
    union
    {
        htls_net_t htls_quic_net;               /**< 网络抽象 */
        htls_net_t net;                         /**< 兼容旧名称 */
    };
    union
    {
        htls_role_t htls_quic_role;             /**< 角色 */
        htls_role_t role;                       /**< 兼容旧名称 */
    };
    uint32_t idle_timeout_ms;                   /**< 空闲超时 */
    uint32_t max_datagram_size;                 /**< 最大接收/通告数据报大小，有效范围1200~2048；发送单帧负载上限448字节 */
    uint32_t initial_max_data;                  /**< 连接级初始流控 */
    uint32_t initial_max_stream_data;           /**< 流级初始流控 */
    uint32_t initial_max_streams_bidi;          /**< 初始双向流数 */
    uint32_t initial_max_streams_uni;           /**< 初始单向流数 */
    uint32_t max_stream_table;                  /**< 流表容量上限；0表示HTLS_QUIC_MAX_STREAM_TABLE */
    uint32_t max_ack_delay_ms;                  /**< 最大ACK延迟（毫秒），0表示立即ACK */
    uint32_t initial_rtt_ms;                    /**< 初始RTT估计（毫秒） */
    union
    {
        uint32_t htls_quic_version;             /**< 客户端初始QUIC版本，0表示v1 */
        uint32_t version;                       /**< 兼容旧名称 */
    };
    struct
    {
        unsigned retry_enabled:1;               /**< 服务端是否启用Retry */
        unsigned disable_migration:1;           /**< MIN profile：禁用主动迁移 */
        unsigned disable_connection_id:1;       /**< MIN profile：禁用CID轮换 */
    } flags;
    const uint8_t *retry_key;                   /**< Retry token密钥 */
    size_t retry_key_length;
    const uint8_t *preferred_address_ipv4;      /**< 首选IPv4地址（4字节） */
    uint16_t preferred_address_port;            /**< 首选端口 */
    const uint8_t *preferred_address_cid;       /**< 首选地址连接ID */
    size_t preferred_address_cid_length;
    const uint8_t *initial_source_connection_id;/**< 本端初始CID */
    size_t initial_source_connection_id_length;
    const uint8_t *initial_destination_connection_id;/**< 客户端初始目的CID */
    size_t initial_destination_connection_id_length;
}   htls_quic_config_t;

/** \brief 初始化QUIC配置 */
void htls_quic_config_init(htls_quic_config_t *config,htls_role_t role);

/** \brief 按QUIC profile初始化配置
 *
 * QUIC始终使用TLS1.3；冲突时采用保守回退。
 */
htls_profile_status_t htls_quic_config_init_profile(htls_quic_config_t *config,htls_role_t role,htls_quic_profile_t profile);

/** \brief 将QUIC profile应用到已有配置
 *
 * 保留调用方已设置的网络回调/证书/CID等指针，仅覆盖profile相关字段。
 */
htls_profile_status_t htls_quic_config_apply_profile(htls_quic_config_t *config,htls_quic_profile_t profile);

/** \brief 设置网络回调 */
void htls_quic_config_set_io(htls_quic_config_t *config,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr);

/** \brief 设置非阻塞I/O（转发到底层TLS配置） */
void htls_quic_config_set_nonblocking(htls_quic_config_t *config,bool nonblocking);

/** \brief 设置QUIC上下文锁回调（转发到底层TLS配置）
 *
 * 仅当两个回调均非空时启用，否则视为不加锁。
 * htls不实现递归加锁，回调需自行提供递归锁语义（如递归互斥锁）。
 */
void htls_quic_config_set_lock(htls_quic_config_t *config,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);

/** \brief 设置空闲超时 */
void htls_quic_config_set_idle_timeout(htls_quic_config_t *config,uint32_t idle_timeout_ms);

/** \brief 设置最大ACK延迟 */
void htls_quic_config_set_ack_delay(htls_quic_config_t *config,uint32_t max_ack_delay_ms);

/** \brief 设置初始RTT估计 */
void htls_quic_config_set_initial_rtt(htls_quic_config_t *config,uint32_t initial_rtt_ms);

/** \brief 设置客户端初始QUIC版本 */
void htls_quic_config_set_version(htls_quic_config_t *config,uint32_t version);

/** \brief 配置服务端Retry */
void htls_quic_config_set_retry(htls_quic_config_t *config,bool enabled,const uint8_t *key,size_t key_length);

/** \brief 设置首选地址 */
void htls_quic_config_set_preferred_address(htls_quic_config_t *config,const uint8_t ipv4[4],uint16_t port,const uint8_t *cid,size_t cid_length);

/** \brief 设置最大接收/通告数据报大小
 *
 * 有效范围 1200~2048，超出范围的配置在 htls_quic_config_check() 中失败。
 * 发送路径单帧负载上限为 448 字节，实际发送数据报小于该配置值。
 */
void htls_quic_config_set_max_datagram_size(htls_quic_config_t *config,uint32_t max_datagram_size);

/** \brief 设置初始CID
 *
 * \param config htls_quic_config_t* 配置
 * \param cid const uint8_t* CID
 * \param length size_t CID长度
 * \param destination bool 是否为客户端初始目的CID
 */
void htls_quic_config_set_initial_connection_id(htls_quic_config_t *config,const uint8_t *cid,size_t length,bool destination);

/** \brief 设置QUIC可选HSM证书私钥绑定与有状态算法 */
void htls_quic_config_set_hsm_binding(htls_quic_config_t *config,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm);
#if HTLS_ENABLE_OPS_HOOKS
/** \brief 设置QUIC运维/审计/日志/遥测钩子表（转发到底层TLS配置） */
bool htls_quic_config_set_ops_hooks(htls_quic_config_t *config,const htls_ops_hooks_t *hooks);
#endif

/** \brief 检查配置 */
bool htls_quic_config_check(const htls_quic_config_t *config);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_QUIC_CONFIG_H__
