/***************************************************************
 * Name:      htls_tls_config.h
 * Purpose:   声明htls配置
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_TLS_CONFIG_H__
#define __HTLS_TLS_CONFIG_H__
#include "htls_types.h"
#include "htls_ech.h"
#include "htls_net.h"
#include "htls_ops.h"
#include "../../hcrypto/hx509/hx509_hsm.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct htls_session_cache htls_session_cache_t;
typedef struct htls_certificate_store htls_certificate_store_t;
typedef struct htls_ticket_key_ring htls_ticket_key_ring_t;

/** \brief 会话票据密钥环最大密钥数量 */
#define HTLS_TICKET_KEY_RING_MAX_KEYS 8

/** \brief 外部PSK条目（多identity） */
typedef struct
{
    union
    {
        const uint8_t *htls_tls_identity;
        const uint8_t *identity;
    };
    size_t identity_length;
    const uint8_t *psk;
    size_t psk_length;
}   htls_psk_entry_t;

/** \brief 自定义扩展出现位置 */
#define HTLS_CUSTOM_EXTENSION_CLIENT_HELLO          (1u<<0)
#define HTLS_CUSTOM_EXTENSION_SERVER_HELLO          (1u<<1)
#define HTLS_CUSTOM_EXTENSION_ENCRYPTED_EXTENSIONS  (1u<<2)
#define HTLS_CUSTOM_EXTENSION_CERTIFICATE           (1u<<3)

/** \brief 自定义扩展发送回调
 *
 * 将扩展负载写入buffer，容量capacity，长度写入length。
 * 返回false表示放弃握手；length>capacity或>0xFFFF视为失败。
 */
typedef bool (*htls_custom_extension_build_callback_t)(void *usr,uint32_t context,uint8_t *buffer,size_t capacity,size_t *length);

/** \brief 自定义扩展解析回调
 *
 * data/length为收到的扩展负载。返回false表示握手失败。
 */
typedef bool (*htls_custom_extension_parse_callback_t)(void *usr,uint32_t context,const uint8_t *data,size_t length);

typedef struct
{
    uint16_t type;                                  /**< 扩展类型，禁止使用已注册标准类型 */
    uint32_t contexts;                              /**< HTLS_CUSTOM_EXTENSION_* 按位或 */
    htls_custom_extension_build_callback_t build;   /**< 发送回调，可为NULL */
    htls_custom_extension_parse_callback_t parse;   /**< 解析回调，可为NULL */
    void *usr;                                      /**< 回调用户参数 */
}   htls_custom_extension_t;

typedef struct
{
    const htls_custom_extension_t *extensions;
    size_t count;
}   htls_custom_extension_set_t;

/** \brief 配置profile */
typedef enum
{
    HTLS_TLS_PROFILE_DEFAULT = 0,       /**< 默认：保持原行为，min/max留0，等价TLS1.2（不启用TLS1.3） */
    HTLS_TLS_PROFILE_MIN     = 1,       /**< 最小上下文：TLS1.0~1.2，小缓冲 */
    HTLS_TLS_PROFILE_FULL    = 2        /**< 全功能：TLS1.0~1.3、会话票据、PHA、最大缓冲 */
}   htls_tls_profile_t;

/** \brief HSM有状态证书密钥算法 */
typedef enum
{
    HTLS_HSM_STATEFUL_NONE = 0,         /**< 不使用有状态证书密钥 */
    HTLS_HSM_STATEFUL_LMS  = 1,         /**< LMS */
    HTLS_HSM_STATEFUL_HSS  = 2,         /**< HSS/LMS */
    HTLS_HSM_STATEFUL_XMSS = 3          /**< XMSS */
}   htls_hsm_stateful_algorithm_t;

/** \brief TLS1.3混合KEM组（OpenSSL tlsgroups.h） */
#define HTLS_HYBRID_KEM_GROUP_SECP256R1MLKEM512  0x11E9
#define HTLS_HYBRID_KEM_GROUP_MLKEM512X25519     0x11EA
#define HTLS_HYBRID_KEM_GROUP_SECP256R1MLKEM768  0x11EB
#define HTLS_HYBRID_KEM_GROUP_X25519MLKEM768     0x11EC
#define HTLS_HYBRID_KEM_GROUP_SECP384R1MLKEM1024 0x11ED
#define HTLS_HYBRID_KEM_GROUP_CURVESM2MLKEM768   0x11EE
#define HTLS_HYBRID_KEM_GROUP_MLKEM1024X448      0x11EF

/** \brief 配置内可保存的混合组上限 */
#define HTLS_MAX_HYBRID_KEM_GROUPS 7

/** \brief RFC7250证书类型 */
#define HTLS_CERTIFICATE_TYPE_X509             0
#define HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY   2
/** \brief 配置内可保存的RFC7250证书类型数量上限 */
#define HTLS_MAX_CERTIFICATE_TYPES 8

/** \brief RFC7919 FFDHE组 */
#define HTLS_FFDHE2048 256
#define HTLS_FFDHE3072 257
#define HTLS_FFDHE4096 258
#define HTLS_FFDHE6144 0x0103
#define HTLS_FFDHE8192 0x0104

/** \brief 配置内可保存的TLS1.3 FFDHE组上限 */
#define HTLS_MAX_TLS13_FFDHE_GROUPS 5

/** \brief profile应用结果 */
typedef enum
{
    HTLS_PROFILE_STATUS_OK = 0,             /**< 组合有效 */
    HTLS_PROFILE_STATUS_FALLBACK = 1,       /**< 存在冲突，已保守回退 */
    HTLS_PROFILE_STATUS_INVALID = 2         /**< 非法组合/参数 */
}   htls_profile_status_t;

typedef enum
{
    HTLS_VERIFY_DEFAULT = 0,            /**< 默认：验证对端证书；无信任锚时失败。显式NONE才跳过 */
    HTLS_VERIFY_NONE    = 1,            /**< 不验证对端证书 */
    HTLS_VERIFY_PEER    = 2             /**< 必须验证对端证书 */
}   htls_verify_mode_t;

typedef struct
{
    struct
    {
        unsigned require_hostname:1;
        unsigned request_client_certificate:1;
        unsigned require_client_certificate:1;
        unsigned require_client_ca_match:1;
        unsigned request_ocsp_stapling:1;
        unsigned verify_ocsp_stapling:1;
        unsigned revocation_soft_fail:1;
        unsigned send_fallback_scsv:1;
        unsigned request_session_ticket:1;
        unsigned omit_signature_algorithms:1;   /**< ClientHello省略扩展；CertificateRequest发送空列表(按SHA1回退) */
        unsigned post_handshake_auth:1;
        unsigned early_data:1;
        unsigned raw_public_key:1;              /**< TLS1.3启用Raw Public Key（RFC7250） */
        unsigned request_sct:1;                 /**< ClientHello请求SCT扩展（RFC6962） */
        unsigned prefer_sha3_signatures:1;      /**< 客户端证书签名优先SHA3 */
        unsigned hybrid_kem:1;                  /**< TLS1.3启用X25519MLKEM768(0x11EC)，默认关闭 */
        unsigned no_renegotiation:1;            /**< TLS1.2禁止重协商（RFC5746） */
        unsigned early_data_replay_cache:1;     /**< 启用内置0-RTT重放缓存（服务端） */
        unsigned ech_enabled:1;                 /**< 启用ECH（客户端offer/服务端配置） */
        unsigned ech_fallback:1;                /**< 客户端ECH被拒时接受outer握手（默认abort） */
        unsigned nonblocking:1;                 /**< 非阻塞I/O：回调返回0时立即返回WANT_* */
        unsigned tls13_ffdhe:1;                 /**< TLS1.3启用配置的FFDHE key_share/HRR，默认关闭 */
    } flags;

    uint16_t hybrid_kem_groups[HTLS_MAX_HYBRID_KEM_GROUPS]; /**< 配置的混合KEM组，按优先级排列 */
    size_t hybrid_kem_group_count;                          /**< 混合KEM组数量，0表示按flags使用默认X25519MLKEM768 */

    union
    {
        htls_role_t htls_tls_role;          /**< 客户端或服务器端 */
        htls_role_t role;                   /**< 兼容旧名称 */
    };

    union
    {
        const uint8_t *htls_tls_certificate;
        const uint8_t *certificate;             /**< 本端叶证书DER，服务器端必须提供 */
    };
    size_t certificate_length;

    const htls_certificate_t *certificate_chain; /**< 本端证书链，第一张为叶证书 */
    size_t certificate_chain_count;

    const uint8_t *rsa_n;                   /**< 服务器RSA私钥模数 */
    size_t rsa_n_length;
    const uint8_t *rsa_e;                   /**< 服务器RSA公钥指数 */
    size_t rsa_e_length;
    const uint8_t *rsa_d;                   /**< 服务器RSA私钥指数 */
    size_t rsa_d_length;
    const uint8_t *rsa_p;                   /**< RSA CRT p */
    size_t rsa_p_length;
    const uint8_t *rsa_q;                   /**< RSA CRT q */
    size_t rsa_q_length;
    const uint8_t *rsa_dp;                  /**< RSA CRT dp */
    size_t rsa_dp_length;
    const uint8_t *rsa_dq;                  /**< RSA CRT dq */
    size_t rsa_dq_length;
    const uint8_t *rsa_qinv;                /**< RSA CRT qinv */
    size_t rsa_qinv_length;

    htls_ec_curve_t ec_curve;               /**< 服务器EC曲线 */
    const uint8_t *ec_private_key;          /**< 服务器EC私钥 */
    size_t ec_private_key_length;

    htls_eddsa_algorithm_t eddsa_algorithm; /**< 服务器EdDSA算法 */
    const uint8_t *eddsa_private_key;       /**< 服务器EdDSA私钥种子 */
    size_t eddsa_private_key_length;
    htls_pq_signature_algorithm_t pq_signature_algorithm; /**< PQ签名算法(ML-DSA/SLH-DSA) */
    const uint8_t *pq_private_key;          /**< PQ签名私钥(ML-DSA扩展私钥或SLH-DSA私钥) */
    size_t pq_private_key_length;
    const uint8_t *dsa_p;                   /**< DSA p */
    size_t dsa_p_length;
    const uint8_t *dsa_q;                   /**< DSA q */
    size_t dsa_q_length;
    const uint8_t *dsa_g;                   /**< DSA g */
    size_t dsa_g_length;
    const uint8_t *dsa_x;                   /**< DSA 私钥x */
    size_t dsa_x_length;
    const uint8_t *sm2_private_key;         /**< SM2私钥(32字节) */
    size_t sm2_private_key_length;
    const uint8_t *dh_private_key;          /**< 静态DH私钥x（大端字节串） */
    size_t dh_private_key_length;
    htls_gost_curve_t gost_curve;           /**< GOST R 34.10-2012证书/签名曲线 */
    const uint8_t *gost_private_key;        /**< GOST R 34.10-2012私钥（大端字节串） */
    size_t gost_private_key_length;

    htls_rsa_signature_t rsa_signature;     /**< RSA证书签名方式 */
    htls_etm_mode_t encrypt_then_mac;       /**< Encrypt-then-MAC策略 */
    uint32_t max_early_data_size;           /**< 服务端允许的最大0-RTT字节数，0为禁用 */

    const uint8_t *psk;                     /**< 外部PSK */
    size_t psk_length;
    const uint8_t *psk_identity;            /**< 外部PSK身份 */
    size_t psk_identity_length;
    const htls_psk_entry_t *psk_entries;    /**< 外部PSK多identity列表 */
    size_t psk_entry_count;
    uint8_t psk_key_exchange_modes;         /**< TLS1.3外部PSK模式，0为默认psk_dhe_ke优先并允许psk_ke */

    const char *srp_username;               /**< SRP客户端用户名 */
    const char *srp_password;               /**< SRP客户端密码 */
    htls_srp_verifier_callback_t srp_verifier_callback; /**< SRP服务端verifier查询回调 */
    void *srp_verifier_usr;                 /**< SRP服务端回调用户参数 */
    uint16_t srp_group_bits;                /**< SRP组位数1024/1536/2048，0为默认2048 */

    const uint8_t *trust_anchor;            /**< 客户端信任锚证书DER */
    size_t trust_anchor_length;
    const htls_certificate_t *trust_anchors; /**< 客户端多信任锚列表 */
    size_t trust_anchor_count;
    const char *server_name;                /**< 客户端校验的主机名 */
    htls_verify_mode_t verify_mode;         /**< 证书验证模式 */
    const htls_certificate_t *client_trust_anchors; /**< 客户端证书信任锚 */
    size_t client_trust_anchor_count;

    htls_verify_callback_t verify_callback; /**< 应用层附加证书校验回调 */
    void *verify_usr;
    const uint8_t *ocsp_response;           /**< 服务器OCSP响应 */
    size_t ocsp_response_length;
    const uint8_t *ocsp_nonce;              /**< OCSP请求nonce，可为空 */
    size_t ocsp_nonce_length;
    const uint8_t *signed_certificate_timestamp; /**< 服务器SCT扩展数据 */
    size_t signed_certificate_timestamp_length;
    htls_ocsp_response_callback_t ocsp_response_callback; /**< 客户端OCSP响应回调 */
    void *ocsp_response_usr;
    htls_revocation_mode_t revocation_mode; /**< 吊销检查模式 */
    union
    {
        const htls_certificate_t *htls_tls_crls;
        const htls_certificate_t *crls;         /**< CRL列表 */
    };
    size_t crl_count;
    const htls_certificate_t *ocsp_responses; /**< OCSP响应列表 */
    size_t ocsp_response_count;
    uint32_t revocation_max_age;            /**< 吊销检查最大有效期秒，0为默认86400 */
    uint32_t session_ticket_lifetime;       /**< TLS1.3会话票据生命周期秒，0为默认86400 */
    uint32_t ticket_age_tolerance_ms;       /**< TLS1.3 ticket age允许偏差毫秒，0为默认10000 */
    htls_revocation_fetch_callback_t revocation_fetch_callback; /**< CRL/OCSP获取回调 */
    void *revocation_fetch_usr;

    const char * const *alpn_protocols;     /**< ALPN协议列表 */
    size_t alpn_protocol_count;

    htls_sni_callback_t sni_callback;       /**< 服务器SNI回调 */
    void *sni_usr;

    htls_session_cache_t *session_cache;    /**< 会话缓存，可为空 */
    union
    {
        const uint8_t *quic_transport_parameters;/**< QUIC transport parameters原始编码 */
        const void *ech_config;             /**< ECH配置（TLS；与QUIC transport parameters互斥） */
    };
    size_t quic_transport_parameters_length;
    htls_early_data_replay_check_t early_data_replay_check; /**< 0-RTT重放检查回调，为空则服务器不启用0-RTT */
    void *early_data_replay_usr;            /**< 0-RTT重放检查回调用户参数 */
    const uint16_t *signature_algorithms;     /**< 自定义signature_algorithms，可为空 */
    size_t signature_algorithm_count;         /**< 自定义signature_algorithms列表长度 */
    const uint16_t *certificate_signature_algorithms; /**< signature_algorithms_cert，可为空 */
    size_t certificate_signature_algorithm_count;     /**< signature_algorithms_cert列表长度 */
    size_t max_certificate_chain;                     /**< 最大证书链长度，0表示默认 */
    uint16_t max_record_size;               /**< 最大记录明文大小，0为默认 */
    uint16_t max_handshake_size;            /**< 最大握手消息大小，0为默认 */
    uint16_t max_transcript_size;           /**< 原始握手消息缓冲大小，0为默认 */
    const uint8_t *session_ticket_key;      /**< 服务器会话票据密钥 */
    size_t session_ticket_key_length;
    const uint8_t *session_ticket_keys;     /**< 多代会话票据密钥列表 */
    size_t session_ticket_key_count;        /**< 多代会话票据密钥数量 */

    const htls_certificate_store_t *certificate_store; /**< 服务器证书存储，可为空 */
    const htls_custom_extension_set_t *custom_extensions; /**< 自定义扩展集合，可为空 */

    const uint16_t *cipher_suites;          /**< 允许的加密套件，为空使用默认列表 */
    size_t cipher_suite_count;
    uint16_t single_cipher_suite;           /**< 单个加密套件，0表示未设置 */

    uint16_t min_version;                   /**< 最低协议版本，0表示默认（DEFAULT profile下等价TLS1.2） */
    uint16_t max_version;                   /**< 最高协议版本，0表示默认（DEFAULT profile下等价TLS1.2） */

    union
    {
        htls_net_t htls_tls_net;            /**< 网络抽象 */
        htls_net_t net;                     /**< 兼容旧名称 */
    };

    htls_keylog_callback_t keylog_callback; /**< NSS keylog回调，可为空 */
    void *keylog_usr;
    htls_msg_callback_t msg_callback;       /**< 握手/记录消息回调，可为空 */
    void *msg_usr;                           /**< 回调用户参数 */
    uint16_t tls13_ffdhe_groups[HTLS_MAX_TLS13_FFDHE_GROUPS]; /**< TLS1.3 FFDHE组列表，按优先级排列 */
    size_t tls13_ffdhe_group_count;         /**< TLS1.3 FFDHE组数量，0表示使用默认全组 */
    htls_lock_callback_t lock_callback;     /**< 上下文锁定回调，仅与unlock_callback同时非空时生效 */
    htls_unlock_callback_t unlock_callback; /**< 上下文解锁回调，仅与lock_callback同时非空时生效 */
    void *lock_usr;                         /**< 锁回调用户参数 */
    uint8_t server_certificate_types[HTLS_MAX_CERTIFICATE_TYPES]; /**< 可接受的服务器证书类型(RFC7250)，空表示默认{X.509} */
    size_t server_certificate_type_count;   /**< 服务器证书类型列表长度 */
    uint8_t client_certificate_types[HTLS_MAX_CERTIFICATE_TYPES]; /**< 可接受的客户端证书类型(RFC7250)，空表示默认{X.509} */
    size_t client_certificate_type_count;   /**< 客户端证书类型列表长度 */
    htls_persist_config_t early_data_replay_persist; /**< 0-RTT重放缓存/票据密钥持久化回调配置，默认禁用 */
    htls_ticket_key_ring_t *ticket_key_ring; /**< 服务端会话票据密钥环，可为空；与显式票据密钥互斥 */
    const hx509_hsm_key_binding_t *hsm_key; /**< 可选HSM证书私钥绑定，NULL保持软件私钥路径 */
    htls_hsm_stateful_algorithm_t hsm_stateful_algorithm; /**< HSM有状态证书签名算法 */
#if HTLS_ENABLE_OPS_HOOKS
    const htls_ops_hooks_t *ops_hooks; /**< 可选运维/审计/日志/遥测钩子表，NULL保持默认行为 */
#endif
}   htls_tls_config_t;

/** \brief 初始化配置
 */
void htls_tls_config_init(htls_tls_config_t *config,htls_role_t role,htls_tls_profile_t profile);

/** \brief 仅应用TLS profile相关字段（不清空网络/证书等指针）
 *
 * 供DTLS/QUIC profile初始化复用。
 */
void htls_tls_config_apply_profile(htls_tls_config_t *config,htls_role_t role,htls_tls_profile_t profile);

/** \brief 设置RFC7250服务器证书类型列表
 *
 * types取值HTLS_CERTIFICATE_TYPE_X509(0)/HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY(2)，
 * 不允许重复、空列表或未知类型。types为NULL且count为0时清除显式列表，恢复隐式{X.509}。
 * 未配置显式列表且旧flags.raw_public_key置位时按仅{RPK}处理。
 */
bool htls_tls_config_set_server_certificate_types(htls_tls_config_t *config,const uint8_t *types,size_t count);

/** \brief 设置RFC7250客户端证书类型列表
 *
 * 参数与服务器证书类型列表相同；未配置时默认为隐式{X.509}。
 */
bool htls_tls_config_set_client_certificate_types(htls_tls_config_t *config,const uint8_t *types,size_t count);

/** \brief 设置网络回调（流式） */
void htls_tls_config_set_io(htls_tls_config_t *config,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *io_usr);

/** \brief 设置网络对象
 *
 * 复制net到配置中；net为NULL时恢复默认流式空网络。
 */
void htls_tls_config_set_net(htls_tls_config_t *config,const htls_net_t *net);

/** \brief 设置本端证书与证书链
 */
void htls_tls_config_set_certificate(htls_tls_config_t *config,const uint8_t *certificate,size_t certificate_length,const htls_certificate_t *certificate_chain,size_t certificate_chain_count);

/** \brief 设置RSA私钥
 */
void htls_tls_config_set_rsa_private_key(htls_tls_config_t *config,const uint8_t *rsa_n,size_t rsa_n_length,const uint8_t *rsa_e,size_t rsa_e_length,const uint8_t *rsa_d,size_t rsa_d_length);

/** \brief 设置RSA CRT参数
 */
void htls_tls_config_set_rsa_crt(htls_tls_config_t *config,const uint8_t *rsa_p,size_t rsa_p_length,const uint8_t *rsa_q,size_t rsa_q_length,const uint8_t *rsa_dp,size_t rsa_dp_length,const uint8_t *rsa_dq,size_t rsa_dq_length,const uint8_t *rsa_qinv,size_t rsa_qinv_length);

/** \brief 设置EC私钥
 */
void htls_tls_config_set_ec_private_key(htls_tls_config_t *config,htls_ec_curve_t ec_curve,const uint8_t *ec_private_key,size_t ec_private_key_length);

/** \brief 设置EdDSA私钥
 *
 * \param algorithm Ed25519或Ed448
 * \param eddsa_private_key 私钥种子（Ed25519为32字节，Ed448为57字节）
 */
void htls_tls_config_set_eddsa_private_key(htls_tls_config_t *config,htls_eddsa_algorithm_t algorithm,const uint8_t *eddsa_private_key,size_t eddsa_private_key_length);

/** \brief 设置PQ签名私钥(ML-DSA/SLH-DSA)
 *
 * \param algorithm ML-DSA或SLH-DSA参数集
 * \param pq_private_key FIPS私钥(ML-DSA为扩展私钥，SLH-DSA为私钥)
 * \param pq_private_key_length 私钥长度
 */
void htls_tls_config_set_pq_private_key(htls_tls_config_t *config,htls_pq_signature_algorithm_t algorithm,const uint8_t *pq_private_key,size_t pq_private_key_length);

/** \brief 设置可选HSM证书私钥绑定
 *
 * binding为借用指针，生命周期需覆盖上下文；配置后私钥签名、解密与密钥协商均通过HSM
 * 对象策略执行，失败、策略拒绝或未支持时不回落软件私钥。NULL恢复原有软件私钥路径。
 */
void htls_tls_config_set_hsm_key_binding(htls_tls_config_t *config,const hx509_hsm_key_binding_t *binding);

/** \brief 设置HSM有状态证书签名算法
 *
 * 仅在使用HSM绑定的LMS/HSS/XMSS有状态密钥时生效；NONE表示无状态算法。
 */
void htls_tls_config_set_hsm_stateful_signature(htls_tls_config_t *config,htls_hsm_stateful_algorithm_t algorithm);

/** \brief 设置DSA私钥(p,q,g,x) */
void htls_tls_config_set_dsa_private_key(htls_tls_config_t *config,const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,const uint8_t *g,size_t g_length,const uint8_t *x,size_t x_length);

/** \brief 设置SM2私钥 */
void htls_tls_config_set_sm2_private_key(htls_tls_config_t *config,const uint8_t *private_key,size_t private_key_length);

/** \brief 设置服务器静态DH私钥（大端字节串x） */
void htls_tls_config_set_dh_private_key(htls_tls_config_t *config,const uint8_t *private_key,size_t private_key_length);

/** \brief 设置GOST R 34.10-2012私钥
 *
 * \param config htls_tls_config_t* 配置
 * \param curve htls_gost_curve_t GOST曲线
 * \param private_key const uint8_t* 私钥（大端字节串，长度等于曲线坐标字节数）
 * \param private_key_length size_t 私钥长度
 */
void htls_tls_config_set_gost_private_key(htls_tls_config_t *config,htls_gost_curve_t curve,const uint8_t *private_key,size_t private_key_length);

/** \brief 设置RSA证书签名方式
 */
void htls_tls_config_set_rsa_signature(htls_tls_config_t *config,htls_rsa_signature_t rsa_signature);

/** \brief 设置Encrypt-then-MAC策略
 */
void htls_tls_config_set_encrypt_then_mac(htls_tls_config_t *config,htls_etm_mode_t encrypt_then_mac);

/** \brief 设置证书验证参数
 */
void htls_tls_config_set_verify(htls_tls_config_t *config,htls_verify_mode_t verify_mode,const uint8_t *trust_anchor,size_t trust_anchor_length,const char *server_name,bool require_hostname);

/** \brief 设置客户端证书认证参数
 */
void htls_tls_config_set_client_auth(htls_tls_config_t *config,bool request_client_certificate,bool require_client_certificate,const htls_certificate_t *client_trust_anchors,size_t client_trust_anchor_count);

/** \brief 设置协议版本与加密套件
 */
void htls_tls_config_set_protocol(htls_tls_config_t *config,uint16_t min_version,uint16_t max_version,const uint16_t *cipher_suites,size_t cipher_suite_count);

/** \brief 设置ALPN协议列表
 */
void htls_tls_config_set_alpn(htls_tls_config_t *config,const char * const *alpn_protocols,size_t alpn_protocol_count);

/** \brief 设置SNI回调
 */
void htls_tls_config_set_sni_callback(htls_tls_config_t *config,htls_sni_callback_t sni_callback,void *sni_usr);

/** \brief 设置证书验证回调
 */
void htls_tls_config_set_verify_callback(htls_tls_config_t *config,htls_verify_callback_t verify_callback,void *verify_usr);

/** \brief 设置OCSP stapling参数
 */
void htls_tls_config_set_ocsp(htls_tls_config_t *config,bool request_ocsp_stapling,const uint8_t *ocsp_response,size_t ocsp_response_length,htls_ocsp_response_callback_t ocsp_response_callback,void *ocsp_response_usr);

/** \brief 设置OCSP请求nonce */
void htls_tls_config_set_ocsp_nonce(htls_tls_config_t *config,const uint8_t *nonce,size_t nonce_length);

/** \brief 设置服务器SCT扩展数据 */
void htls_tls_config_set_signed_certificate_timestamp(htls_tls_config_t *config,const uint8_t *sct,size_t sct_length);

/** \brief 设置OCSP stapling验签
 */
void htls_tls_config_set_verify_ocsp_stapling(htls_tls_config_t *config,bool verify_ocsp_stapling);

/** \brief 设置吊销检查参数
 */
void htls_tls_config_set_revocation(htls_tls_config_t *config,htls_revocation_mode_t revocation_mode,bool revocation_soft_fail,const htls_certificate_t *crls,size_t crl_count,const htls_certificate_t *ocsp_responses,size_t ocsp_response_count);

/** \brief 设置吊销检查最大有效期
 */
void htls_tls_config_set_revocation_max_age(htls_tls_config_t *config,uint32_t revocation_max_age);

/** \brief 设置CRL/OCSP获取回调
 *
 * 回调返回的data由回调使用hmalloc分配，htls使用hfree释放。
 */
void htls_tls_config_set_revocation_fetch(htls_tls_config_t *config,htls_revocation_fetch_callback_t revocation_fetch_callback,void *usr);

/** \brief 设置会话缓存
 */
void htls_tls_config_set_session_cache(htls_tls_config_t *config,htls_session_cache_t *session_cache);

/** \brief 设置QUIC transport parameters编码 */
void htls_tls_config_set_quic_transport_parameters(htls_tls_config_t *config,const uint8_t *parameters,size_t length);
/** \brief 设置0-RTT重放检查回调
 *
 * 服务器只有设置该回调后才会协商TLS1.3 0-RTT。回调返回true表示票据未重放，
 * 返回false表示拒绝早期数据但继续完整握手。
 */
void htls_tls_config_set_early_data_replay_check(htls_tls_config_t *config,htls_early_data_replay_check_t callback,void *usr);

/** \brief 设置0-RTT重放缓存持久化回调
 *
 * 仅在内置重放缓存模式（htls_tls_config_set_early_data_replay_cache）下生效；
 * 外部early_data_replay_check回调仍优先并由应用自行持久化。
 * 配置后服务端上下文首次创建时自动加载已存重放缓存；接受0-RTT前必须调用
 * persist->replay_consume原子消费回调并保存更新后的缓存。回调缺失/失败/数据损坏/
 * 回滚时拒绝0-RTT并回退完整1-RTT握手。persist为NULL或全零禁用持久化。
 */
void htls_tls_config_set_early_data_replay_persistence(htls_tls_config_t *config,const htls_persist_config_t *persist);

/** \brief 启用/禁用内置0-RTT重放缓存（服务端）
 *
 * 未设置外部回调时，启用后使用进程级共享的内存缓存；外部回调存在时回调优先。
 * 缓存按需分配，默认关闭（保持未启用0-RTT时无缓存的既有行为）。
 * 缓存为进程级共享：窗口取最近一次启用setter的值；容量在首次创建缓存时确定。
 * 同一进程内多连接共享，多实例/持久化由应用负责。缓存内部使用进程级互斥
 * （C11原子或hdefaults互斥）保护，可并发调用；无C11原子且无可用hdefaults
 * 互斥的平台必须改用外部early_data_replay_check回调。
 * \param window_ms 重放时间窗毫秒，0使用默认600000
 * \param capacity 缓存条目上限，0使用默认256（最大4096）
 */
void htls_tls_config_set_early_data_replay_cache(htls_tls_config_t *config,bool enable,uint32_t window_ms,uint32_t capacity);

/** \brief 客户端启用ECH并设置ECHConfigList（需保持结构体生命周期覆盖连接） */
void htls_tls_config_set_ech_client(htls_tls_config_t *config,const htls_ech_client_config_t *ech_config);

/** \brief 服务端启用ECH并设置ECH配置/私钥集合（需保持结构体生命周期覆盖连接） */
void htls_tls_config_set_ech_server(htls_tls_config_t *config,const htls_ech_server_config_t *ech_config);

/** \brief 设置客户端ECH被拒策略：false=abort(默认)，true=fallback接受outer握手 */
void htls_tls_config_set_ech_fallback(htls_tls_config_t *config,bool fallback);

/** \brief 设置服务端允许的最大0-RTT早期数据字节数
 *
 * 0表示禁用。仅在同时设置0-RTT重放检查回调时才会在NST中通告。
 */
void htls_tls_config_set_max_early_data_size(htls_tls_config_t *config,uint32_t max_early_data_size);

/** \brief 设置TLS1.3会话票据生命周期（秒） */
void htls_tls_config_set_session_ticket_lifetime(htls_tls_config_t *config,uint32_t lifetime_seconds);

/** \brief 设置TLS1.3 ticket age允许偏差（毫秒） */
void htls_tls_config_set_ticket_age_tolerance(htls_tls_config_t *config,uint32_t tolerance_ms);

/** \brief 设置signature_algorithms列表 */
void htls_tls_config_set_signature_algorithms(htls_tls_config_t *config,const uint16_t *algorithms,size_t count);

/** \brief 设置signature_algorithms_cert列表
 *
 * \param config htls_tls_config_t* 配置
 * \param algorithms const uint16_t* TLS签名方案列表
 * \param count size_t 列表长度
 */
void htls_tls_config_set_certificate_signature_algorithms(htls_tls_config_t *config,const uint16_t *algorithms,size_t count);

/** \brief 设置最大证书链长度
 *
 * \param config htls_tls_config_t* 配置
 * \param max_chain size_t 最大证书数量（2~HTLS_MAX_CERTIFICATE_CHAIN）
 */
void htls_tls_config_set_max_certificate_chain(htls_tls_config_t *config,size_t max_chain);

/** \brief 设置客户端是否发送TLS_FALLBACK_SCSV
 *
 * \param config htls_tls_config_t* 配置
 * \param enable bool 是否发送
 */
void htls_tls_config_set_send_fallback_scsv(htls_tls_config_t *config,bool enable);

/** \brief 启用/禁用TLS1.2安全重协商（RFC5746）
 *
 * 默认允许；禁用后服务端对客户端发起的重协商发送no_renegotiation warning，
 * 客户端htls_renegotiate()返回错误。
 */
void htls_tls_config_set_no_renegotiation(htls_tls_config_t *config,bool disable);

/** \brief 设置NSS keylog回调
 */
void htls_tls_config_set_keylog(htls_tls_config_t *config,htls_keylog_callback_t callback,void *usr);

/** \brief 启用/禁用TLS1.3 X25519MLKEM768混合组
 *
 * 默认关闭。启用后客户端会发送该组key_share，服务端会优先选择该组；
 * 对端不支持时仍可回退到X25519/P-256。
 */
void htls_tls_config_set_hybrid_kem(htls_tls_config_t *config,bool enable);

/** \brief 设置TLS1.3混合KEM组（单个，启用混合KEM）
 *
 * group取HTLS_HYBRID_KEM_GROUP_*。非法组不修改配置。
 */
void htls_tls_config_set_hybrid_kem_group(htls_tls_config_t *config,uint16_t group);

/** \brief 设置TLS1.3混合KEM组列表（按优先级，启用混合KEM）
 *
 * 仅保留受支持的混合组并去重，最多HTLS_MAX_HYBRID_KEM_GROUPS个。
 * groups为NULL或count为0时清除列表，保留flags.hybrid_kem原值。
 */
void htls_tls_config_set_hybrid_kem_groups(htls_tls_config_t *config,const uint16_t *groups,size_t count);

/** \brief 设置TLS1.3 FFDHE组（单个，启用TLS1.3 FFDHE）
 *
 * group取HTLS_FFDHE2048/3072/4096/6144/8192。非法组不修改配置。
 * 仅在显式启用后TLS1.3才会通告/协商FFDHE，不影响TLS1.2默认行为。
 */
void htls_tls_config_set_tls13_ffdhe_group(htls_tls_config_t *config,uint16_t group);

/** \brief 设置TLS1.3 FFDHE组列表（按优先级，启用TLS1.3 FFDHE）
 *
 * 仅保留受支持的FFDHE组并去重，最多HTLS_MAX_TLS13_FFDHE_GROUPS个。
 * groups为NULL、count为0或全部非法时清除列表并关闭TLS1.3 FFDHE。
 */
void htls_tls_config_set_tls13_ffdhe_groups(htls_tls_config_t *config,const uint16_t *groups,size_t count);

/** \brief 设置上下文锁回调
 *
 * 仅当lock_callback与unlock_callback均非空时启用；仅设置其中一个视为未启用。
 * 回调随配置复制到上下文，创建后修改配置不影响已创建的上下文。
 * 回调在公共上下文API入口调用lock_callback(usr)，退出前调用unlock_callback(usr)；
 * 默认均为NULL，不产生额外锁调用。
 * htls不实现递归加锁；若同一线程在用户回调中重入同一上下文或多个对象共用同一回调，
 * 需由锁定回调提供递归锁语义（如递归互斥锁）。
 */
void htls_tls_config_set_lock(htls_tls_config_t *config,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);
#if HTLS_ENABLE_OPS_HOOKS
/** \brief 设置运维/审计/日志/遥测钩子表（NULL清除；钩子表需满足版本/大小校验）
 *
 * 钩子表由调用方持有且生命周期覆盖引用它的上下文；配置复制后修改钩子表内容
 * 会影响已创建上下文。返回false表示参数无效或钩子表未通过校验。
 * 钩子回调在上下文锁释放后分发，不在内部持锁期间调用。
 */
bool htls_tls_config_set_ops_hooks(htls_tls_config_t *config,const htls_ops_hooks_t *hooks);
#endif

/** \brief 设置非阻塞I/O语义
 *
 * 启用后网络回调返回0时立即返回HTLS_WANT_READ/HTLS_WANT_WRITE。
 */
void htls_tls_config_set_nonblocking(htls_tls_config_t *config,bool nonblocking);

/** \brief 查询非阻塞I/O语义 */
bool htls_tls_config_get_nonblocking(const htls_tls_config_t *config);

/** \brief 设置消息/记录回调
 */
void htls_tls_config_set_msg_callback(htls_tls_config_t *config,htls_msg_callback_t callback,void *usr);

/** \brief 设置会话票据参数
 */
void htls_tls_config_set_session_ticket(htls_tls_config_t *config,bool request_session_ticket,const uint8_t *session_ticket_key,size_t session_ticket_key_length);

/** \brief 设置多代会话票据密钥
 *
 * keys为连续存储的多个密钥，每个长度为 session_ticket_key_length。
 * 第一个密钥用于新票据，其余密钥用于解密旧票据。
 */
void htls_tls_config_set_session_ticket_keys(htls_tls_config_t *config,const uint8_t *session_ticket_keys,size_t session_ticket_key_length,size_t session_ticket_key_count);

/** \brief 设置服务端会话票据密钥环
 *
 * ring由应用创建并保持生命周期覆盖所有引用它的上下文；清除显式票据密钥设置。
 * 若密钥环配置了持久化，服务端上下文首次创建时会自动加载已存密钥环；
 * 加载失败时该上下文按无票据密钥处理（拒绝恢复/0-RTT并回退完整握手）。
 * ring为NULL时清除密钥环设置。
 */
void htls_tls_config_set_session_ticket_key_ring(htls_tls_config_t *config,htls_ticket_key_ring_t *ring);

/** \brief 创建会话票据密钥环
 *
 * key_length仅支持16/24/32字节；capacity为可保存密钥代数，1~HTLS_TICKET_KEY_RING_MAX_KEYS，
 * 0使用默认4。新密钥位于索引0，用于签发票据；其余旧密钥用于解密旧票据。
 */
htls_ticket_key_ring_t *htls_ticket_key_ring_create(size_t key_length,size_t capacity);

/** \brief 释放会话票据密钥环并清零密钥 */
void htls_ticket_key_ring_free(htls_ticket_key_ring_t *ring);

/** \brief 设置会话票据密钥环锁回调（仅两者同时非空时启用） */
void htls_ticket_key_ring_set_lock(htls_ticket_key_ring_t *ring,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);

/** \brief 设置会话票据密钥环持久化回调配置（NULL或全零禁用） */
void htls_ticket_key_ring_set_persistence(htls_ticket_key_ring_t *ring,const htls_persist_config_t *persist);

/** \brief 设置密钥环中的密钥列表（索引0用于签发，后续用于解密） */
bool htls_ticket_key_ring_set_keys(htls_ticket_key_ring_t *ring,const uint8_t *keys,size_t key_length,size_t key_count);

/** \brief 轮换会话票据密钥
 *
 * new_key插入索引0，旧密钥依次后移，超出capacity的最旧密钥丢弃并安全清零。
 * 配置持久化时自动调用保存回调；保存失败时回滚内存密钥并返回false。
 */
bool htls_ticket_key_ring_rotate(htls_ticket_key_ring_t *ring,const uint8_t *new_key,size_t key_length);

/** \brief 获取密钥环密钥数量 */
size_t htls_ticket_key_ring_count(const htls_ticket_key_ring_t *ring);

/** \brief 从持久化存储加载密钥环（不存在视为成功并保持原状；损坏/错误密钥/回滚返回false） */
bool htls_ticket_key_ring_load_persistent(htls_ticket_key_ring_t *ring);

/** \brief 保存密钥环到持久化存储 */
bool htls_ticket_key_ring_save_persistent(htls_ticket_key_ring_t *ring);

/** \brief 导出受保护的密钥环序列化数据（data通过hmalloc分配，使用htls_persist_free释放） */
bool htls_ticket_key_ring_export(htls_ticket_key_ring_t *ring,const htls_persist_config_t *persist,uint8_t **data,size_t *length);

/** \brief 导入受保护的密钥环序列化数据（校验失败/回滚时保持原状并返回false） */
bool htls_ticket_key_ring_import(htls_ticket_key_ring_t *ring,const htls_persist_config_t *persist,const uint8_t *data,size_t length);

/** \brief 设置缓冲区大小
 */
void htls_tls_config_set_buffer_sizes(htls_tls_config_t *config,uint16_t max_record_size,uint16_t max_handshake_size);

/** \brief 设置最大记录大小
 */
void htls_tls_config_set_max_record_size(htls_tls_config_t *config,uint16_t max_record_size);

/** \brief 设置最大握手消息大小
 */
void htls_tls_config_set_max_handshake_size(htls_tls_config_t *config,uint16_t max_handshake_size);

/** \brief 设置原始握手消息缓冲大小
 *
 * 用于EdDSA客户端证书等需要完整握手消息的签名/验签场景。
 */
void htls_tls_config_set_max_transcript_size(htls_tls_config_t *config,uint16_t max_transcript_size);

/** \brief 创建会话缓存
 */
htls_session_cache_t *htls_session_cache_create(size_t capacity);

/** \brief 释放会话缓存
 */
void htls_session_cache_free(htls_session_cache_t *cache);

/** \brief 设置会话缓存锁回调
 *
 * 多次调用会覆盖之前的回调。仅当两个回调均非空时启用，否则视为不加锁。
 * 同一线程嵌套访问时htls会再次调用锁回调，需由回调提供递归锁语义或避免嵌套。
 */
void htls_session_cache_set_lock(htls_session_cache_t *cache,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);

/** \brief 设置会话缓存有效期
 *
 * timeout单位为秒，0表示不按时间过期。默认86400秒。
 */
void htls_session_cache_set_timeout(htls_session_cache_t *cache,uint32_t timeout);

/** \brief 清空会话缓存
 */
void htls_session_cache_clear(htls_session_cache_t *cache);

/** \brief 获取会话数量
 */
size_t htls_session_cache_count(const htls_session_cache_t *cache);

/** \brief 按会话ID移除缓存条目
 */
bool htls_session_cache_remove_by_id(htls_session_cache_t *cache,const uint8_t *id,size_t id_length);

/** \brief 按服务器名称移除缓存条目
 */
bool htls_session_cache_remove_by_host(htls_session_cache_t *cache,const char *host);

/** \brief 设置会话缓存持久化回调
 *
 * 客户端首次创建引用该缓存的上下文时自动加载已存票据；NST/会话缓存更新后自动保存，
 * 过期清理/删除/清空同步更新或删除持久化数据。保存失败不破坏当前连接，
 * 标记持久化失败并停止自动保存（可通过htls_session_cache_save_persistent显式重试）。
 * 损坏/截断/错误密钥/错误版本/回滚数据被拒绝且不导入任何票据。
 */
void htls_session_cache_set_persistence(htls_session_cache_t *cache,const htls_persist_config_t *persist);

/** \brief 从持久化存储加载会话票据（不存在视为成功；损坏/回滚返回false） */
bool htls_session_cache_load_persistent(htls_session_cache_t *cache);

/** \brief 保存会话票据到持久化存储（无有效条目时调用删除回调） */
bool htls_session_cache_save_persistent(htls_session_cache_t *cache);

/** \brief 查询会话缓存是否处于保存失败状态（失败后自动保存暂停） */
bool htls_session_cache_persistence_failed(const htls_session_cache_t *cache);

/** \brief 导出受保护的会话缓存序列化数据（data通过hmalloc分配，使用htls_persist_free释放） */
bool htls_session_cache_export(htls_session_cache_t *cache,const htls_persist_config_t *persist,uint8_t **data,size_t *length);

/** \brief 导入受保护的会话缓存序列化数据（校验失败/回滚时保持原状并返回false） */
bool htls_session_cache_import(htls_session_cache_t *cache,const htls_persist_config_t *persist,const uint8_t *data,size_t length);

/** \brief 导出内置0-RTT重放缓存（受保护序列化数据，使用htls_persist_free释放） */
bool htls_replay_cache_export(const htls_persist_config_t *persist,uint8_t **data,size_t *length);

/** \brief 导入内置0-RTT重放缓存（损坏/回滚时保持原状并返回false） */
bool htls_replay_cache_import(const htls_persist_config_t *persist,const uint8_t *data,size_t length);

/** \brief 保存内置0-RTT重放缓存到持久化存储（无有效条目时调用删除回调） */
bool htls_replay_cache_save_persistent(const htls_persist_config_t *persist);

/** \brief 从持久化存储加载内置0-RTT重放缓存（不存在视为成功；损坏/回滚返回false） */
bool htls_replay_cache_load_persistent(const htls_persist_config_t *persist);

/** \brief 设置角色
 */
void htls_tls_config_set_role(htls_tls_config_t *config,htls_role_t role);

/** \brief 设置服务器名称
 */
void htls_tls_config_set_server_name(htls_tls_config_t *config,const char *server_name);

/** \brief 设置外部PSK与身份（TLS1.2 PSK/ECDHE-PSK）
 *
 * \param config htls_tls_config_t* 配置
 * \param psk const uint8_t* 预共享密钥
 * \param psk_length size_t 密钥长度
 * \param identity const uint8_t* PSK身份
 * \param identity_length size_t 身份长度
 *
 */
void htls_tls_config_set_psk(htls_tls_config_t *config,const uint8_t *psk,size_t psk_length,const uint8_t *identity,size_t identity_length);

/** \brief 设置外部PSK多identity列表（服务端按identity查找，客户端使用第一个）
 *
 * \param config htls_tls_config_t* 配置
 * \param entries const htls_psk_entry_t* 条目数组
 * \param count size_t 条目数量
 *
 */
void htls_tls_config_set_psk_entries(htls_tls_config_t *config,const htls_psk_entry_t *entries,size_t count);

/** \brief 设置TLS1.3外部PSK密钥交换模式
 *
 * modes为HTLS_TLS13_PSK_KE/HTLS_TLS13_PSK_DHE_KE位组合，0表示默认(优先DHE，允许KE)。
 */
void htls_tls_config_set_psk_key_exchange_modes(htls_tls_config_t *config,uint8_t modes);

/** \brief 设置SRP客户端凭据（RFC5054）
 *
 * username/password由调用方保持有效；仅在显式配置SRP套件时生效。
 */
void htls_tls_config_set_srp_client(htls_tls_config_t *config,const char *username,const char *password);

/** \brief 设置SRP服务端verifier查询回调
 *
 * 仅在显式配置SRP套件时生效。
 */
void htls_tls_config_set_srp_server(htls_tls_config_t *config,htls_srp_verifier_callback_t callback,void *usr);

/** \brief 设置SRP组位数
 *
 * 支持1024/1536/2048，其他值忽略；0恢复默认2048。
 */
void htls_tls_config_set_srp_group(htls_tls_config_t *config,uint16_t bits);

/** \brief 计算SRP verifier
 *
 * verifier = g^x mod N，x = SHA1(s | SHA1(I | ":" | P))。
 * verifier_size至少为bits/8；输出长度写入verifier_length。
 */
int htls_srp_create_verifier(const char *username,const char *password,
        const uint8_t *salt,size_t salt_length,uint16_t bits,
        uint8_t *verifier,size_t verifier_size,size_t *verifier_length);

/** \brief 设置信任锚
 */
void htls_tls_config_set_trust_anchor(htls_tls_config_t *config,const uint8_t *trust_anchor,size_t trust_anchor_length);

/** \brief 设置客户端多信任锚
 *
 * trust_anchors数组在上下文生命周期内必须保持有效。
 */
void htls_tls_config_set_trust_anchors(htls_tls_config_t *config,const htls_certificate_t *trust_anchors,size_t trust_anchor_count);

/** \brief 设置加密套件列表
 */
void htls_tls_config_set_cipher_suites(htls_tls_config_t *config,const uint16_t *cipher_suites,size_t cipher_suite_count);

/** \brief 设置单个加密套件
 */
void htls_tls_config_set_cipher_suite(htls_tls_config_t *config,uint16_t cipher_suite);

/** \brief 设置最低协议版本
 */
void htls_tls_config_set_min_version(htls_tls_config_t *config,uint16_t min_version);

/** \brief 设置最低TLS版本
 *
 * 支持 HTLS_VERSION_TLS12 与 HTLS_VERSION_TLS13。
 */
void htls_tls_config_set_min_tls_version(htls_tls_config_t *config,uint16_t min_version);

/** \brief 设置最高TLS版本
 *
 * 支持 HTLS_VERSION_TLS12 与 HTLS_VERSION_TLS13。
 */
void htls_tls_config_set_max_tls_version(htls_tls_config_t *config,uint16_t max_version);

/** \brief 设置最高协议版本
 */
void htls_tls_config_set_max_version(htls_tls_config_t *config,uint16_t max_version);

/** \brief 设置是否请求客户端证书
 */
void htls_tls_config_set_request_client_certificate(htls_tls_config_t *config,bool request_client_certificate);

/** \brief 设置是否要求客户端证书
 */
void htls_tls_config_set_require_client_certificate(htls_tls_config_t *config,bool require_client_certificate);

/** \brief 设置客户端证书CA名称严格匹配
 */
void htls_tls_config_set_require_client_ca_match(htls_tls_config_t *config,bool require_client_ca_match);

/** \brief 设置是否请求OCSP stapling
 */
void htls_tls_config_set_request_ocsp_stapling(htls_tls_config_t *config,bool request_ocsp_stapling);

/** \brief 设置OCSP响应
 */
void htls_tls_config_set_ocsp_response(htls_tls_config_t *config,const uint8_t *ocsp_response,size_t ocsp_response_length);

/** \brief 设置是否强制校验主机名
 */
void htls_tls_config_set_require_hostname(htls_tls_config_t *config,bool require_hostname);

/** \brief 设置证书验证模式
 */
void htls_tls_config_set_verify_mode(htls_tls_config_t *config,htls_verify_mode_t verify_mode);

/** \brief 证书公钥类型掩码
 *
 * 用于证书存储按客户端能力选择证书。
 * 值为0表示不限制。
 */
#define HTLS_CERTIFICATE_KEY_MASK_RSA        0x01
#define HTLS_CERTIFICATE_KEY_MASK_RSA_PSS    0x02
#define HTLS_CERTIFICATE_KEY_MASK_EC         0x04
#define HTLS_CERTIFICATE_KEY_MASK_ED25519    0x08
#define HTLS_CERTIFICATE_KEY_MASK_ED448      0x10
#define HTLS_CERTIFICATE_KEY_MASK_PQ         0x20
#define HTLS_CERTIFICATE_KEY_MASK_DH         0x40
#define HTLS_CERTIFICATE_KEY_MASK_GOST       0x80
#define HTLS_CERTIFICATE_KEY_MASK_ALL        0xFF

/** \brief EC签名能力掩码（用于证书存储按TLS1.3签名方案选择曲线）
 *
 * 值为0表示不按EC曲线过滤。
 */
#define HTLS_EC_SIG_CAP_GENERIC              0x01  /**< 普通ECDSA方案任意曲线 */
#define HTLS_EC_SIG_CAP_BRAINPOOL256         0x02  /**< brainpoolP256r1专用方案 */
#define HTLS_EC_SIG_CAP_BRAINPOOL384         0x04  /**< brainpoolP384r1专用方案 */
#define HTLS_EC_SIG_CAP_BRAINPOOL512         0x08  /**< brainpoolP512r1专用方案 */

/** \brief 服务器证书条目
 *
 * 该结构只保存指针，证书与私钥内存由调用方管理。
 * server_name为NULL时作为默认证书。
 */
typedef struct
{
    const char *server_name;

    union
    {
        const uint8_t *htls_tls_certificate;
        const uint8_t *certificate;
    };
    size_t certificate_length;
    const htls_certificate_t *certificate_chain;
    size_t certificate_chain_count;

    const uint8_t *rsa_n;
    size_t rsa_n_length;
    const uint8_t *rsa_e;
    size_t rsa_e_length;
    const uint8_t *rsa_d;
    size_t rsa_d_length;
    const uint8_t *rsa_p;
    size_t rsa_p_length;
    const uint8_t *rsa_q;
    size_t rsa_q_length;
    const uint8_t *rsa_dp;
    size_t rsa_dp_length;
    const uint8_t *rsa_dq;
    size_t rsa_dq_length;
    const uint8_t *rsa_qinv;
    size_t rsa_qinv_length;

    htls_ec_curve_t ec_curve;
    const uint8_t *ec_private_key;
    size_t ec_private_key_length;

    htls_eddsa_algorithm_t eddsa_algorithm;
    const uint8_t *eddsa_private_key;
    size_t eddsa_private_key_length;

    htls_pq_signature_algorithm_t pq_signature_algorithm;
    const uint8_t *pq_private_key;
    size_t pq_private_key_length;
    const uint8_t *dh_private_key;
    size_t dh_private_key_length;
    htls_gost_curve_t gost_curve;
    const uint8_t *gost_private_key;
    size_t gost_private_key_length;
    const hx509_hsm_key_binding_t *hsm_key; /**< 可选HSM私钥绑定，借用语义 */
    htls_hsm_stateful_algorithm_t hsm_stateful_algorithm; /**< HSM有状态证书签名算法 */
}   htls_server_certificate_t;

/** \brief 设置服务器证书条目的HSM私钥绑定与有状态算法 */
void htls_server_certificate_set_hsm_binding(htls_server_certificate_t *certificate,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm);

/** \brief 创建证书存储
 */
htls_certificate_store_t *htls_certificate_store_create(size_t capacity);

/** \brief 释放证书存储
 *
 * 不会释放调用方传入的证书与私钥内存。
 */
void htls_certificate_store_free(htls_certificate_store_t *store);

/** \brief 设置证书存储锁回调
 *
 * 仅当lock_callback与unlock_callback均非空时启用，否则视为不加锁。
 * 同一线程嵌套访问时htls会再次调用锁回调，需由回调提供递归锁语义或避免嵌套。
 * 回调保护存储内部状态；select返回的条目指针在存储释放前保持稳定，
 * 但调用方不得在持有返回指针期间并发调用build_chains修改该条目。
 */
void htls_certificate_store_set_lock(htls_certificate_store_t *store,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);

/** \brief 添加CA证书到存储
 *
 * 仅保存指针，用于自动构建证书链。
 */
bool htls_certificate_store_add_ca(htls_certificate_store_t *store,const uint8_t *ca_certificate,size_t ca_certificate_length);

/** \brief 添加服务器证书条目
 */
bool htls_certificate_store_add_server_certificate(htls_certificate_store_t *store,const htls_server_certificate_t *certificate);

/** \brief 使用CA证书池构建缺失的证书链
 */
bool htls_certificate_store_build_chains(htls_certificate_store_t *store);

/** \brief 获取证书条目数量
 */
size_t htls_certificate_store_count(const htls_certificate_store_t *store);

/** \brief 按SNI选择证书条目
 *
 * 先精确匹配server_name，再尝试通配符，最后返回默认条目。
 */
const htls_server_certificate_t *htls_certificate_store_select(const htls_certificate_store_t *store,const char *server_name);

/** \brief 按SNI与客户端能力选择证书条目
 *
 * key_types为HTLS_CERTIFICATE_KEY_MASK_*的按位或，0表示不限制。
 * 先按名称匹配，再在同名条目中选择公钥类型兼容的条目。
 * 无兼容条目时返回NULL。
 */
const htls_server_certificate_t *htls_certificate_store_select_ex(const htls_certificate_store_t *store,const char *server_name,uint8_t key_types);

/** \brief 按SNI、客户端公钥类型与EC签名能力选择证书条目
 *
 * ec_capabilities为HTLS_EC_SIG_CAP_*的按位或，0表示不按曲线过滤。
 * 同名条目中按顺序回退到第一个兼容条目；无兼容条目时返回NULL。
 */
const htls_server_certificate_t *htls_certificate_store_select_for_signature(const htls_certificate_store_t *store,const char *server_name,uint8_t key_types,uint8_t ec_capabilities);

typedef struct htls_credentials htls_credentials_t;

/** \brief 创建凭据对象
 *
 * 使用hmalloc分配，需使用htls_credentials_free释放。
 */
htls_credentials_t *htls_credentials_create(void);

/** \brief 释放凭据对象
 */
void htls_credentials_free(htls_credentials_t *credentials);

/** \brief 设置凭据对象锁回调
 *
 * 仅当lock_callback与unlock_callback均非空时启用，否则视为不加锁。
 * 同一线程嵌套访问时htls会再次调用锁回调，需由回调提供递归锁语义或避免嵌套。
 */
void htls_credentials_set_lock(htls_credentials_t *credentials,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);

/** \brief 从PEM加载证书及证书链
 *
 * 支持一个或多个CERTIFICATE块，第一张为叶证书。
 */
bool htls_credentials_load_certificate_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);

/** \brief 从PEM加载RSA私钥
 */
bool htls_credentials_load_rsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);

/** \brief 从PEM加载EC私钥
 */
bool htls_credentials_load_ec_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);

/** \brief 从PEM加载EdDSA私钥
 *
 * 支持PKCS#8的Ed25519/Ed448私钥，自动识别算法。
 */
bool htls_credentials_load_eddsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);

/** \brief 从PEM加载PQ签名私钥(ML-DSA/SLH-DSA)
 *
 * 支持PKCS#8的ML-DSA/SLH-DSA私钥，自动识别算法。
 */
bool htls_credentials_load_pq_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);

/** \brief 从PEM加载私钥（支持ENCRYPTED PRIVATE KEY）
 *
 * \param credentials htls_credentials_t* 凭据
 * \param pem const uint8_t* PEM数据
 * \param pem_length size_t PEM长度
 * \param password const char* 密码，未加密时可为NULL
 * \return bool 是否成功
 */
bool htls_credentials_load_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length,const char *password);

/** \brief 从PKCS#12加载证书及私钥
 *
 * \param credentials htls_credentials_t* 凭据
 * \param pfx const uint8_t* PFX DER
 * \param pfx_length size_t PFX长度
 * \param password const char* 密码，可为NULL
 * \return bool 是否成功
 */
bool htls_credentials_load_pkcs12(htls_credentials_t *credentials,const uint8_t *pfx,size_t pfx_length,const char *password);

/** \brief 设置凭据对象的HSM私钥绑定与有状态算法
 *
 * binding为借用指针，NULL保持原有软件私钥路径。
 */
void htls_credentials_set_hsm_binding(htls_credentials_t *credentials,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm);

/** \brief 将凭据应用到配置
 *
 * 凭据对象必须在上下文生命周期内保持有效。
 */
bool htls_tls_config_set_credentials(htls_tls_config_t *config,const htls_credentials_t *credentials);

/** \brief 设置服务器证书存储
 *
 * 存储对象必须在上下文生命周期内保持有效，可被多个上下文共享。
 */
void htls_tls_config_set_certificate_store(htls_tls_config_t *config,const htls_certificate_store_t *certificate_store);

/** \brief 设置自定义扩展集合
 *
 * 集合与其中的扩展数组必须在上下文生命周期内保持有效。
 * 扩展类型必须唯一、非标准类型，最多8条；TLS1.3不允许在ServerHello发送自定义扩展。
 */
void htls_tls_config_set_custom_extensions(htls_tls_config_t *config,const htls_custom_extension_set_t *extensions);

/** \brief 运行期重载服务器证书/私钥
 *
 * 不会影响已经建立的其他连接。
 * 配置上下文锁回调后，本接口与其他公共上下文API之间自动串行化。
 */
bool htls_context_reload_server_certificate(htls_context_t *context,const htls_server_certificate_t *certificate);

/** \brief 向证书存储追加新证书（最新条目优先）
 *
 * 存储采用追加式更新：新加入的同名条目优先；旧条目保留以保护已建立连接。
 * 配置存储锁回调后，本接口与其他公共存储API之间自动串行化。
 */
bool htls_certificate_store_reload_server_certificate(htls_certificate_store_t *store,const htls_server_certificate_t *certificate);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_TLS_CONFIG_H__
