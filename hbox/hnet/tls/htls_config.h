/***************************************************************
 * Name:      htls_config.h
 * Purpose:   声明htls配置
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_CONFIG_H__
#define __HTLS_CONFIG_H__
#include "htls_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct htls_session_cache htls_session_cache_t;
typedef struct htls_certificate_store htls_certificate_store_t;

typedef enum
{
    HTLS_VERIFY_DEFAULT = 0,            /**< 有信任锚时验证，否则跳过 */
    HTLS_VERIFY_NONE    = 1,            /**< 不验证对端证书 */
    HTLS_VERIFY_PEER    = 2             /**< 必须验证对端证书 */
}   htls_verify_mode_t;

typedef struct
{
    htls_role_t role;                       /**< 客户端或服务器端 */

    const uint8_t *certificate;             /**< 本端叶证书DER，服务器端必须提供 */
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

    htls_rsa_signature_t rsa_signature;     /**< RSA证书签名方式 */
    htls_etm_mode_t encrypt_then_mac;       /**< Encrypt-then-MAC策略 */

    const uint8_t *trust_anchor;            /**< 客户端信任锚证书DER */
    size_t trust_anchor_length;
    const char *server_name;                /**< 客户端校验的主机名 */
    htls_verify_mode_t verify_mode;         /**< 证书验证模式 */
    bool require_hostname;                  /**< 是否强制校验主机名 */

    bool request_client_certificate;        /**< 服务器是否请求客户端证书 */
    bool require_client_certificate;        /**< 服务器是否要求客户端证书 */
    bool require_client_ca_match;           /**< 客户端证书CA名称不匹配时是否拒绝发送 */
    const htls_certificate_t *client_trust_anchors; /**< 客户端证书信任锚 */
    size_t client_trust_anchor_count;

    htls_verify_callback_t verify_callback; /**< 应用层附加证书校验回调 */
    void *verify_usr;

    bool request_ocsp_stapling;             /**< 客户端是否请求OCSP stapling */
    const uint8_t *ocsp_response;           /**< 服务器OCSP响应 */
    size_t ocsp_response_length;
    htls_ocsp_response_callback_t ocsp_response_callback; /**< 客户端OCSP响应回调 */
    void *ocsp_response_usr;
    bool verify_ocsp_stapling;              /**< 是否自动验证OCSP stapling响应 */
    htls_revocation_mode_t revocation_mode; /**< 吊销检查模式 */
    bool revocation_soft_fail;              /**< 吊销检查软失败 */
    const htls_certificate_t *crls;         /**< CRL列表 */
    size_t crl_count;
    const htls_certificate_t *ocsp_responses; /**< OCSP响应列表 */
    size_t ocsp_response_count;
    uint32_t revocation_max_age;            /**< 吊销检查最大有效期秒，0为默认86400 */
    htls_revocation_fetch_callback_t revocation_fetch_callback; /**< CRL/OCSP获取回调 */
    void *revocation_fetch_usr;

    const char * const *alpn_protocols;     /**< ALPN协议列表 */
    size_t alpn_protocol_count;

    htls_sni_callback_t sni_callback;       /**< 服务器SNI回调 */
    void *sni_usr;

    htls_session_cache_t *session_cache;    /**< 会话缓存，可为空 */
    uint16_t max_record_size;               /**< 最大记录明文大小，0为默认 */
    uint16_t max_handshake_size;            /**< 最大握手消息大小，0为默认 */
    uint16_t max_transcript_size;           /**< 原始握手消息缓冲大小，0为默认 */

    bool request_session_ticket;            /**< 客户端是否请求会话票据 */
    const uint8_t *session_ticket_key;      /**< 服务器会话票据密钥 */
    size_t session_ticket_key_length;
    const uint8_t *session_ticket_keys;     /**< 多代会话票据密钥列表 */
    size_t session_ticket_key_count;        /**< 多代会话票据密钥数量 */

    const htls_certificate_store_t *certificate_store; /**< 服务器证书存储，可为空 */

    const uint16_t *cipher_suites;          /**< 允许的加密套件，为空使用默认列表 */
    size_t cipher_suite_count;
    uint16_t single_cipher_suite;           /**< 单个加密套件，0表示未设置 */

    uint16_t min_version;                   /**< 最低协议版本，0表示默认 */
    uint16_t max_version;                   /**< 最高协议版本，0表示默认 */

    htls_read_callback_t read_callback;     /**< 网络读回调 */
    htls_write_callback_t write_callback;   /**< 网络写回调 */
    void *io_usr;                           /**< 回调用户参数 */
}   htls_config_t;

/** \brief 初始化配置
 */
void htls_config_init(htls_config_t *config,htls_role_t role);

/** \brief 设置网络回调
 */
void htls_config_set_io(htls_config_t *config,htls_read_callback_t read_callback,htls_write_callback_t write_callback,void *io_usr);

/** \brief 设置本端证书与证书链
 */
void htls_config_set_certificate(htls_config_t *config,const uint8_t *certificate,size_t certificate_length,const htls_certificate_t *certificate_chain,size_t certificate_chain_count);

/** \brief 设置RSA私钥
 */
void htls_config_set_rsa_private_key(htls_config_t *config,const uint8_t *rsa_n,size_t rsa_n_length,const uint8_t *rsa_e,size_t rsa_e_length,const uint8_t *rsa_d,size_t rsa_d_length);

/** \brief 设置RSA CRT参数
 */
void htls_config_set_rsa_crt(htls_config_t *config,const uint8_t *rsa_p,size_t rsa_p_length,const uint8_t *rsa_q,size_t rsa_q_length,const uint8_t *rsa_dp,size_t rsa_dp_length,const uint8_t *rsa_dq,size_t rsa_dq_length,const uint8_t *rsa_qinv,size_t rsa_qinv_length);

/** \brief 设置EC私钥
 */
void htls_config_set_ec_private_key(htls_config_t *config,htls_ec_curve_t ec_curve,const uint8_t *ec_private_key,size_t ec_private_key_length);

/** \brief 设置EdDSA私钥
 *
 * \param algorithm Ed25519或Ed448
 * \param eddsa_private_key 私钥种子（Ed25519为32字节，Ed448为57字节）
 */
void htls_config_set_eddsa_private_key(htls_config_t *config,htls_eddsa_algorithm_t algorithm,const uint8_t *eddsa_private_key,size_t eddsa_private_key_length);

/** \brief 设置RSA证书签名方式
 */
void htls_config_set_rsa_signature(htls_config_t *config,htls_rsa_signature_t rsa_signature);

/** \brief 设置Encrypt-then-MAC策略
 */
void htls_config_set_encrypt_then_mac(htls_config_t *config,htls_etm_mode_t encrypt_then_mac);

/** \brief 设置证书验证参数
 */
void htls_config_set_verify(htls_config_t *config,htls_verify_mode_t verify_mode,const uint8_t *trust_anchor,size_t trust_anchor_length,const char *server_name,bool require_hostname);

/** \brief 设置客户端证书认证参数
 */
void htls_config_set_client_auth(htls_config_t *config,bool request_client_certificate,bool require_client_certificate,const htls_certificate_t *client_trust_anchors,size_t client_trust_anchor_count);

/** \brief 设置协议版本与加密套件
 */
void htls_config_set_protocol(htls_config_t *config,uint16_t min_version,uint16_t max_version,const uint16_t *cipher_suites,size_t cipher_suite_count);

/** \brief 设置ALPN协议列表
 */
void htls_config_set_alpn(htls_config_t *config,const char * const *alpn_protocols,size_t alpn_protocol_count);

/** \brief 设置SNI回调
 */
void htls_config_set_sni_callback(htls_config_t *config,htls_sni_callback_t sni_callback,void *sni_usr);

/** \brief 设置证书验证回调
 */
void htls_config_set_verify_callback(htls_config_t *config,htls_verify_callback_t verify_callback,void *verify_usr);

/** \brief 设置OCSP stapling参数
 */
void htls_config_set_ocsp(htls_config_t *config,bool request_ocsp_stapling,const uint8_t *ocsp_response,size_t ocsp_response_length,htls_ocsp_response_callback_t ocsp_response_callback,void *ocsp_response_usr);

/** \brief 设置OCSP stapling验签
 */
void htls_config_set_verify_ocsp_stapling(htls_config_t *config,bool verify_ocsp_stapling);

/** \brief 设置吊销检查参数
 */
void htls_config_set_revocation(htls_config_t *config,htls_revocation_mode_t revocation_mode,bool revocation_soft_fail,const htls_certificate_t *crls,size_t crl_count,const htls_certificate_t *ocsp_responses,size_t ocsp_response_count);

/** \brief 设置吊销检查最大有效期
 */
void htls_config_set_revocation_max_age(htls_config_t *config,uint32_t revocation_max_age);

/** \brief 设置CRL/OCSP获取回调
 *
 * 回调返回的data由回调使用hmalloc分配，htls使用hfree释放。
 */
void htls_config_set_revocation_fetch(htls_config_t *config,htls_revocation_fetch_callback_t revocation_fetch_callback,void *usr);

/** \brief 设置会话缓存
 */
void htls_config_set_session_cache(htls_config_t *config,htls_session_cache_t *session_cache);

/** \brief 设置会话票据参数
 */
void htls_config_set_session_ticket(htls_config_t *config,bool request_session_ticket,const uint8_t *session_ticket_key,size_t session_ticket_key_length);

/** \brief 设置多代会话票据密钥
 *
 * keys为连续存储的多个密钥，每个长度为 session_ticket_key_length。
 * 第一个密钥用于新票据，其余密钥用于解密旧票据。
 */
void htls_config_set_session_ticket_keys(htls_config_t *config,const uint8_t *session_ticket_keys,size_t session_ticket_key_length,size_t session_ticket_key_count);

/** \brief 设置缓冲区大小
 */
void htls_config_set_buffer_sizes(htls_config_t *config,uint16_t max_record_size,uint16_t max_handshake_size);

/** \brief 设置最大记录大小
 */
void htls_config_set_max_record_size(htls_config_t *config,uint16_t max_record_size);

/** \brief 设置最大握手消息大小
 */
void htls_config_set_max_handshake_size(htls_config_t *config,uint16_t max_handshake_size);

/** \brief 设置原始握手消息缓冲大小
 *
 * 用于EdDSA客户端证书等需要完整握手消息的签名/验签场景。
 */
void htls_config_set_max_transcript_size(htls_config_t *config,uint16_t max_transcript_size);

/** \brief 创建会话缓存
 */
htls_session_cache_t *htls_session_cache_create(size_t capacity);

/** \brief 释放会话缓存
 */
void htls_session_cache_free(htls_session_cache_t *cache);

/** \brief 设置会话缓存锁回调
 *
 * 多次调用会覆盖之前的回调。回调可为空表示不加锁。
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

/** \brief 设置角色
 */
void htls_config_set_role(htls_config_t *config,htls_role_t role);

/** \brief 设置服务器名称
 */
void htls_config_set_server_name(htls_config_t *config,const char *server_name);

/** \brief 设置信任锚
 */
void htls_config_set_trust_anchor(htls_config_t *config,const uint8_t *trust_anchor,size_t trust_anchor_length);

/** \brief 设置加密套件列表
 */
void htls_config_set_cipher_suites(htls_config_t *config,const uint16_t *cipher_suites,size_t cipher_suite_count);

/** \brief 设置单个加密套件
 */
void htls_config_set_cipher_suite(htls_config_t *config,uint16_t cipher_suite);

/** \brief 设置最低协议版本
 */
void htls_config_set_min_version(htls_config_t *config,uint16_t min_version);

/** \brief 设置最高协议版本
 */
void htls_config_set_max_version(htls_config_t *config,uint16_t max_version);

/** \brief 设置是否请求客户端证书
 */
void htls_config_set_request_client_certificate(htls_config_t *config,bool request_client_certificate);

/** \brief 设置是否要求客户端证书
 */
void htls_config_set_require_client_certificate(htls_config_t *config,bool require_client_certificate);

/** \brief 设置客户端证书CA名称严格匹配
 */
void htls_config_set_require_client_ca_match(htls_config_t *config,bool require_client_ca_match);

/** \brief 设置是否请求OCSP stapling
 */
void htls_config_set_request_ocsp_stapling(htls_config_t *config,bool request_ocsp_stapling);

/** \brief 设置OCSP响应
 */
void htls_config_set_ocsp_response(htls_config_t *config,const uint8_t *ocsp_response,size_t ocsp_response_length);

/** \brief 设置是否强制校验主机名
 */
void htls_config_set_require_hostname(htls_config_t *config,bool require_hostname);

/** \brief 设置证书验证模式
 */
void htls_config_set_verify_mode(htls_config_t *config,htls_verify_mode_t verify_mode);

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
#define HTLS_CERTIFICATE_KEY_MASK_ALL        0x1F

/** \brief 服务器证书条目
 *
 * 该结构只保存指针，证书与私钥内存由调用方管理。
 * server_name为NULL时作为默认证书。
 */
typedef struct
{
    const char *server_name;

    const uint8_t *certificate;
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
}   htls_server_certificate_t;

/** \brief 创建证书存储
 */
htls_certificate_store_t *htls_certificate_store_create(size_t capacity);

/** \brief 释放证书存储
 *
 * 不会释放调用方传入的证书与私钥内存。
 */
void htls_certificate_store_free(htls_certificate_store_t *store);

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

typedef struct htls_credentials htls_credentials_t;

/** \brief 创建凭据对象
 *
 * 使用hmalloc分配，需使用htls_credentials_free释放。
 */
htls_credentials_t *htls_credentials_create(void);

/** \brief 释放凭据对象
 */
void htls_credentials_free(htls_credentials_t *credentials);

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

/** \brief 将凭据应用到配置
 *
 * 凭据对象必须在上下文生命周期内保持有效。
 */
bool htls_config_set_credentials(htls_config_t *config,const htls_credentials_t *credentials);

/** \brief 设置服务器证书存储
 *
 * 存储对象必须在上下文生命周期内保持有效，可被多个上下文共享。
 */
void htls_config_set_certificate_store(htls_config_t *config,const htls_certificate_store_t *certificate_store);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_CONFIG_H__
