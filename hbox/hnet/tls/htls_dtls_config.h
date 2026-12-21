/***************************************************************
 * Name:      htls_dtls_config.h
 * Purpose:   声明htls DTLS配置
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_DTLS_CONFIG_H__
#define __HTLS_DTLS_CONFIG_H__
#include "htls_tls_config.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HTLS_DTLS_VERSION_1_2   0xFEFD
#define HTLS_DTLS_VERSION_1_3   0xFEFC

/** \brief DTLS profile */
typedef enum
{
    HTLS_DTLS_PROFILE_DEFAULT = 0,          /**< 默认：DTLS1.2，标准MTU/重传/抗重放 */
    HTLS_DTLS_PROFILE_MIN     = 1,          /**< 最小：DTLS1.2，小MTU，关闭可选扩展 */
    HTLS_DTLS_PROFILE_FULL    = 2           /**< 全功能：DTLS1.3 + TLS1.3 */
}   htls_dtls_profile_t;

/** \brief DTLS-SRTP保护配置（RFC5764/RFC7714） */
typedef enum
{
    HTLS_SRTP_PROFILE_AES128_CM_HMAC_SHA1_80 = 0x0001,  /**< SRTP_AES128_CM_HMAC_SHA1_80 */
    HTLS_SRTP_PROFILE_AES128_CM_HMAC_SHA1_32 = 0x0002,  /**< SRTP_AES128_CM_HMAC_SHA1_32 */
    HTLS_SRTP_PROFILE_AEAD_AES_128_GCM       = 0x0007,  /**< SRTP_AEAD_AES_128_GCM */
    HTLS_SRTP_PROFILE_AEAD_AES_256_GCM       = 0x0008   /**< SRTP_AEAD_AES_256_GCM */
}   htls_srtp_profile_t;

/** \brief 服务端SRTP保护配置选择策略 */
typedef enum
{
    HTLS_SRTP_POLICY_SERVER_PREFERENCE = 0, /**< 按服务端配置顺序优先 */
    HTLS_SRTP_POLICY_CLIENT_PREFERENCE = 1  /**< 按客户端列表顺序优先 */
}   htls_srtp_policy_t;

#define HTLS_SRTP_MAX_PROFILES   4
#define HTLS_SRTP_MAX_MKI_LENGTH 255

typedef struct
{
    union
    {
        htls_tls_config_t htls_dtls_tls;    /**< 底层TLS配置 */
        htls_tls_config_t tls;              /**< 兼容旧名称 */
    };
    uint16_t dtls_version;                  /**< DTLS版本 */
    uint16_t max_datagram_size;             /**< 最大数据报大小 */
    uint16_t anti_replay_window;            /**< 抗重放窗口 */
    uint32_t retransmit_timeout_ms;         /**< 初始重传超时 */
    uint32_t max_retransmit;                /**< 最大重传次数 */
    const uint8_t *cookie_secret;           /**< cookie密钥 */
    size_t cookie_secret_length;            /**< cookie密钥长度 */
    const uint8_t *connection_id;           /**< DTLS1.3连接ID */
    size_t connection_id_length;            /**< DTLS1.3连接ID长度 */
    htls_srtp_policy_t srtp_policy;         /**< 服务端保护配置选择策略 */
    uint16_t srtp_profiles[HTLS_SRTP_MAX_PROFILES]; /**< SRTP保护配置列表，按优先级排列 */
    size_t srtp_profile_count;              /**< SRTP保护配置数量，0表示不启用 */
    uint8_t srtp_mki[HTLS_SRTP_MAX_MKI_LENGTH]; /**< 本端MKI */
    size_t srtp_mki_length;                 /**< 本端MKI长度 */
}   htls_dtls_config_t;

/** \brief 初始化DTLS配置
 *
 * \param config htls_dtls_config_t* 配置
 * \param role htls_role_t 角色
 * \param profile htls_tls_profile_t 基础profile
 */
void htls_dtls_config_init(htls_dtls_config_t *config,htls_role_t role,htls_tls_profile_t profile);

/** \brief 按DTLS profile初始化配置
 *
 * 冲突时采用保守回退，并通过返回值报告。
 */
htls_profile_status_t htls_dtls_config_init_profile(htls_dtls_config_t *config,htls_role_t role,htls_dtls_profile_t profile);

/** \brief 将DTLS profile应用到已有配置
 *
 * 保留调用方已设置的网络回调/证书等指针，仅覆盖profile相关字段。
 */
htls_profile_status_t htls_dtls_config_apply_profile(htls_dtls_config_t *config,htls_dtls_profile_t profile);

/** \brief 设置DTLS版本 */
void htls_dtls_config_set_version(htls_dtls_config_t *config,uint16_t dtls_version);

/** \brief 设置最大数据报大小 */
void htls_dtls_config_set_max_datagram_size(htls_dtls_config_t *config,uint16_t max_datagram_size);

/** \brief 设置抗重放窗口 */
void htls_dtls_config_set_anti_replay_window(htls_dtls_config_t *config,uint16_t window);

/** \brief 设置重传参数 */
void htls_dtls_config_set_retransmit(htls_dtls_config_t *config,uint32_t timeout_ms,uint32_t max_retransmit);

/** \brief 设置非阻塞I/O语义 */
void htls_dtls_config_set_nonblocking(htls_dtls_config_t *config,bool nonblocking);

/** \brief 设置DTLS上下文锁回调（转发到底层TLS配置）
 *
 * 仅当两个回调均非空时启用，否则视为不加锁。
 * htls不实现递归加锁，回调需自行提供递归锁语义（如递归互斥锁）。
 */
void htls_dtls_config_set_lock(htls_dtls_config_t *config,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);

/** \brief 设置cookie密钥 */
void htls_dtls_config_set_cookie_secret(htls_dtls_config_t *config,const uint8_t *secret,size_t length);

/** \brief 设置DTLS1.3连接ID */
void htls_dtls_config_set_connection_id(htls_dtls_config_t *config,const uint8_t *connection_id,size_t length);

/** \brief 设置DTLS-SRTP保护配置列表
 *
 * 仅保留受支持的配置并去重，最多HTLS_SRTP_MAX_PROFILES个。
 * profiles为NULL或count为0（或全部非法）时清除列表并禁用SRTP。
 */
void htls_dtls_config_set_srtp_profiles(htls_dtls_config_t *config,const uint16_t *profiles,size_t count);

/** \brief 设置DTLS-SRTP本端MKI
 *
 * 长度超过HTLS_SRTP_MAX_MKI_LENGTH或指针非法时不修改配置。
 * 客户端在use_srtp中携带该值；服务端按该值决定是否回显客户端MKI。
 */
void htls_dtls_config_set_srtp_mki(htls_dtls_config_t *config,const uint8_t *mki,size_t length);

/** \brief 设置服务端DTLS-SRTP保护配置选择策略 */
void htls_dtls_config_set_srtp_policy(htls_dtls_config_t *config,htls_srtp_policy_t policy);

/** \brief 设置DTLS可选HSM证书私钥绑定与有状态算法 */
void htls_dtls_config_set_hsm_binding(htls_dtls_config_t *config,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm);
#if HTLS_ENABLE_OPS_HOOKS
/** \brief 设置DTLS运维/审计/日志/遥测钩子表（转发到底层TLS配置） */
bool htls_dtls_config_set_ops_hooks(htls_dtls_config_t *config,const htls_ops_hooks_t *hooks);
#endif

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_DTLS_CONFIG_H__
