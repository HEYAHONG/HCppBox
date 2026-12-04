/***************************************************************
 * Name:      htls_internal.h
 * Purpose:   声明htls内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_INTERNAL_H__
#define __HTLS_INTERNAL_H__
#include "htls.h"
#include "../../hdefaults.h"
#include "../../hcrypto.h"

#include "string.h"

/*
 * 实现TLS 1.2（RFC 5246）：
 *  - 密钥交换：RSA
 *  - 加密套件：TLS_RSA_WITH_AES_128_CBC_SHA
 *              TLS_RSA_WITH_AES_256_CBC_SHA
 *              TLS_RSA_WITH_AES_128_CBC_SHA256
 *              TLS_RSA_WITH_AES_256_CBC_SHA256
 *  - 支持extended master secret与安全重协商扩展
 */

#ifndef HTLS_MAX_PLAINTEXT
#define HTLS_MAX_PLAINTEXT      16384
#endif // HTLS_MAX_PLAINTEXT
#ifndef HTLS_MAX_HANDSHAKE
#define HTLS_MAX_HANDSHAKE      16384
#endif // HTLS_MAX_HANDSHAKE
#ifndef HTLS_MAX_TRANSCRIPT
#define HTLS_MAX_TRANSCRIPT     16384
#endif // HTLS_MAX_TRANSCRIPT
#ifndef HTLS_ENABLE_INSECURE_MTE
#define HTLS_ENABLE_INSECURE_MTE 0
#endif // HTLS_ENABLE_INSECURE_MTE

#define HTLS_MAX_KEY            32

#define HTLS_CONTENT_CHANGE_CIPHER_SPEC 20
#define HTLS_CONTENT_ALERT              21
#define HTLS_CONTENT_HANDSHAKE          22
#define HTLS_CONTENT_APPLICATION_DATA   23

#define HTLS_HANDSHAKE_CLIENT_HELLO         1
#define HTLS_HANDSHAKE_SERVER_HELLO         2
#define HTLS_HANDSHAKE_CERTIFICATE          11
#define HTLS_HANDSHAKE_SERVER_KEY_EXCHANGE  12
#define HTLS_HANDSHAKE_CERTIFICATE_REQUEST  13
#define HTLS_HANDSHAKE_SERVER_HELLO_DONE    14
#define HTLS_HANDSHAKE_CERTIFICATE_VERIFY   15
#define HTLS_HANDSHAKE_CLIENT_KEY_EXCHANGE  16
#define HTLS_HANDSHAKE_NEW_SESSION_TICKET   4
#define HTLS_HANDSHAKE_CERTIFICATE_STATUS   22
#define HTLS_HANDSHAKE_FINISHED             20

#define HTLS_EXTENSION_SERVER_NAME          0x0000
#define HTLS_EXTENSION_MAX_FRAGMENT_LENGTH  0x0001
#define HTLS_EXTENSION_ALPN                 0x0010
#define HTLS_EXTENSION_SUPPORTED_GROUPS     0x000A
#define HTLS_EXTENSION_EC_POINT_FORMATS     0x000B
#define HTLS_EXTENSION_SIGNATURE_ALGORITHMS 0x000D
#define HTLS_EXTENSION_RECORD_SIZE_LIMIT    0x001C
#define HTLS_EXTENSION_ENCRYPT_THEN_MAC     0x0016
#define HTLS_EXTENSION_EXTENDED_MASTER_SECRET 0x0017
#define HTLS_EXTENSION_RENEGOTIATION_INFO   0xFF01

#define HTLS_NAMED_CURVE_SECP224R1          21
#define HTLS_NAMED_CURVE_SECP256K1          22
#define HTLS_NAMED_CURVE_SECP256R1          23
#define HTLS_NAMED_CURVE_SECP384R1          24
#define HTLS_NAMED_CURVE_SECP521R1          25
#define HTLS_NAMED_CURVE_BRAINPOOLP256R1    26
#define HTLS_NAMED_CURVE_X25519             29
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA256 0x0401
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA384 0x0501
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA512 0x0601
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256 0x0403
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384 0x0503
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512 0x0603
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256 0x0804
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384 0x0805
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512 0x0806
#define HTLS_SIGNATURE_ALGORITHM_ED25519 0x0807
#define HTLS_SIGNATURE_ALGORITHM_ED448 0x0808
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256 0x0809
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384 0x080A
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512 0x080B

/* TLS 1.2中对新签名算法使用intrinsic hash值(8) */
#define HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH 0x08

typedef enum
{
    HTLS_CERTIFICATE_KEY_NONE = 0,
    HTLS_CERTIFICATE_KEY_RSA = 1,
    HTLS_CERTIFICATE_KEY_RSA_PSS = 2,
    HTLS_CERTIFICATE_KEY_EC = 3,
    HTLS_CERTIFICATE_KEY_ED25519 = 4,
    HTLS_CERTIFICATE_KEY_ED448 = 5
}   htls_certificate_key_type_t;

typedef struct
{
    bool has_parameters;            /**< 是否携带显式PSS参数 */
    uint8_t hash;                   /**< hpss_hash_algorithm_t */
    uint8_t mgf_hash;               /**< MGF1摘要，hpss_hash_algorithm_t */
    uint8_t salt_length;            /**< PSS盐长度 */
}   htls_rsa_pss_info_t;

#define HTLS_MAX_HASH_LENGTH    48

#define HTLS_MAC_NONE           0
#define HTLS_MAC_SHA1           1
#define HTLS_MAC_SHA256         2
#define HTLS_MAC_SHA384         3

typedef enum
{
    HTLS_PROTECTION_CBC = 0,
    HTLS_PROTECTION_GCM = 1,
    HTLS_PROTECTION_CHACHA20_POLY1305 = 2
}   htls_protection_t;

typedef enum
{
    HTLS_KEY_EXCHANGE_RSA = 0,
    HTLS_KEY_EXCHANGE_ECDHE_RSA = 1,
    HTLS_KEY_EXCHANGE_ECDHE_ECDSA = 2
}   htls_key_exchange_t;

typedef enum
{
    HTLS_PRF_SHA256 = 0,
    HTLS_PRF_SHA384 = 1
}   htls_prf_hash_t;

typedef struct
{
    uint16_t identifier;
    uint8_t mac_key_length;
    uint8_t enc_key_length;
    uint8_t fixed_iv_length;
    uint8_t tag_length;
    uint8_t prf_hash;
    uint8_t protection;
    uint8_t key_exchange;
    uint8_t mac_hash;
}   htls_cipher_suite_info_t;

static const htls_cipher_suite_info_t htls_cipher_suite_infos[]=
{
    {HTLS_CIPHER_RSA_AES128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1},
    {HTLS_CIPHER_RSA_AES256_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1},
    {HTLS_CIPHER_RSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256},
    {HTLS_CIPHER_RSA_AES256_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256},
    {HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE},
    {HTLS_CIPHER_ECDHE_RSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE},
    {HTLS_CIPHER_ECDHE_RSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA256},
    {HTLS_CIPHER_ECDHE_RSA_AES256_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA384},
    {HTLS_CIPHER_ECDHE_RSA_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE},
    {HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE},
    {HTLS_CIPHER_ECDHE_ECDSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE},
    {HTLS_CIPHER_ECDHE_ECDSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA256},
    {HTLS_CIPHER_ECDHE_ECDSA_AES256_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA384},
    {HTLS_CIPHER_ECDHE_ECDSA_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE}
};

static const uint16_t htls_default_cipher_suites[]=
{
    HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256,
    HTLS_CIPHER_ECDHE_RSA_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_ECDHE_RSA_AES256_GCM_SHA384,
    HTLS_CIPHER_ECDHE_RSA_AES128_SHA256,
    HTLS_CIPHER_ECDHE_RSA_AES256_SHA384,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_GCM_SHA384,
    HTLS_CIPHER_ECDHE_ECDSA_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_SHA256,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_SHA384,
    HTLS_CIPHER_RSA_AES128_SHA256,
    HTLS_CIPHER_RSA_AES256_SHA256,
    HTLS_CIPHER_RSA_AES128_SHA,
    HTLS_CIPHER_RSA_AES256_SHA
};

typedef struct
{
    bool valid;
    char host[256];
    uint8_t id[32];
    size_t id_length;
    uint8_t master_secret[48];
    uint16_t cipher_suite;
    uint8_t prf_hash;
    bool use_extended_master_secret;
    int64_t timestamp;
    bool revocation_checked;
    int64_t revocation_check_time;
    uint8_t ticket[256];
    size_t ticket_length;
    bool has_ticket;
}   htls_session_entry_t;

struct htls_session_cache
{
    htls_session_entry_t *entries;
    size_t capacity;
    size_t count;
    uint32_t timeout;
    htls_lock_callback_t lock_callback;
    htls_unlock_callback_t unlock_callback;
    void *lock_usr;
};

static inline bool htls_revocation_policy_active(const htls_config_t *config)
{
    return (config!=NULL) && ((config->verify_ocsp_stapling)
                              || (config->revocation_mode!=HTLS_REVOCATION_NONE));
}

typedef enum
{
    HTLS_STATE_INIT = 0,
    HTLS_STATE_CLIENT_HELLO,
    HTLS_STATE_CLIENT_SERVER_HELLO,
    HTLS_STATE_CLIENT_CERTIFICATE,
    HTLS_STATE_CLIENT_CERTIFICATE_STATUS,
    HTLS_STATE_CLIENT_SERVER_KEY_EXCHANGE,
    HTLS_STATE_CLIENT_CERTIFICATE_REQUEST,
    HTLS_STATE_CLIENT_SERVER_HELLO_DONE,
    HTLS_STATE_CLIENT_KEY_EXCHANGE,
    HTLS_STATE_CLIENT_CERTIFICATE_VERIFY,
    HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_FINISHED,
    HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_WAIT_FINISHED,
    HTLS_STATE_SERVER_CLIENT_HELLO,
    HTLS_STATE_SERVER_SERVER_HELLO,
    HTLS_STATE_SERVER_CERTIFICATE,
    HTLS_STATE_SERVER_CERTIFICATE_STATUS,
    HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE,
    HTLS_STATE_SERVER_CERTIFICATE_REQUEST,
    HTLS_STATE_SERVER_HELLO_DONE,
    HTLS_STATE_SERVER_CLIENT_CERTIFICATE,
    HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE,
    HTLS_STATE_SERVER_CLIENT_CERTIFICATE_VERIFY,
    HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_WAIT_FINISHED,
    HTLS_STATE_SERVER_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_FINISHED,
    HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_RESUME_WAIT_FINISHED,
    HTLS_STATE_CLIENT_RESUME_SEND_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_RESUME_SEND_FINISHED,
    HTLS_STATE_SERVER_RESUME_SEND_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_RESUME_SEND_FINISHED,
    HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_RESUME_WAIT_FINISHED,
    HTLS_STATE_CONNECTED,
    HTLS_STATE_CLOSED,
    HTLS_STATE_ERROR
}   htls_state_t;

typedef struct
{
    uint8_t read_mac[HTLS_MAX_HASH_LENGTH];
    uint8_t write_mac[HTLS_MAX_HASH_LENGTH];
    haes_key_t read_aes;
    haes_key_t write_aes;
}   htls_cbc_protection_t;

typedef struct
{
    haes_gcm_context_t read;
    haes_gcm_context_t write;
}   htls_gcm_protection_t;

typedef union
{
    htls_cbc_protection_t cbc;
    htls_gcm_protection_t gcm;
}   htls_protection_state_t;

typedef struct
{
    uint8_t n[512];
    size_t n_length;
    uint8_t e[16];
    size_t e_length;
}   htls_rsa_peer_key_t;

typedef struct
{
    uint8_t spki[512];
    size_t spki_length;
}   htls_ec_peer_key_t;

typedef union
{
    htls_rsa_peer_key_t rsa;
    htls_ec_peer_key_t ec;
}   htls_peer_key_t;

typedef struct
{
    uint8_t n[512];
    size_t n_length;
    uint8_t e[16];
    size_t e_length;
}   htls_rsa_client_key_t;

typedef struct
{
    uint8_t public_key[67];
    size_t public_key_length;
    uint16_t curve;
}   htls_ec_client_key_t;

typedef struct
{
    uint8_t spki[512];
    size_t spki_length;
}   htls_eddsa_client_key_t;

typedef union
{
    htls_rsa_client_key_t rsa;
    htls_ec_client_key_t ec;
    htls_eddsa_client_key_t eddsa;
}   htls_client_peer_key_t;

typedef struct
{
    uint8_t data[133];
    size_t length;
}   htls_ec_public_t;

typedef union
{
    htls_ec_public_t public_key;
    htls_ec_public_t peer_public_key;
}   htls_ec_public_state_t;

struct htls_context
{
    htls_config_t config;
    htls_role_t role;
    htls_state_t state;

    bool peer_change_cipher_spec;
    bool sent_change_cipher_spec;
    bool read_encrypted;
    bool write_encrypted;
    bool closed;
    bool use_extended_master_secret;
    bool peer_encrypt_then_mac;
    bool encrypt_then_mac;
    bool alert_sent;
    bool peer_fatal_alert;
    bool certificate_is_ec;
    uint8_t certificate_key_type;
    const htls_server_certificate_t *selected_server_certificate;
    uint16_t certificate_ec_named_curve;
    htls_rsa_pss_info_t certificate_pss;
    uint16_t selected_signature_algorithm;
    uint8_t peer_key_type;
    htls_rsa_pss_info_t peer_pss;
    bool client_certificate_requested;
    bool client_certificate_present;
    bool client_certificate_ca_allowed;
    bool client_certificate_rsa_allowed;
    bool client_certificate_rsa_sha384_allowed;
    bool client_certificate_rsa_sha512_allowed;
    bool client_certificate_rsa_pss_sha256_allowed;
    bool client_certificate_rsa_pss_sha384_allowed;
    bool client_certificate_rsa_pss_sha512_allowed;
    bool client_certificate_rsa_pss_pss_sha256_allowed;
    bool client_certificate_rsa_pss_pss_sha384_allowed;
    bool client_certificate_rsa_pss_pss_sha512_allowed;
    bool client_certificate_ecdsa_allowed;
    bool client_certificate_ecdsa_sha256_allowed;
    bool client_certificate_ecdsa_sha384_allowed;
    bool client_certificate_ecdsa_sha512_allowed;
    bool client_certificate_ed25519_allowed;
    bool client_certificate_ed448_allowed;
    bool ocsp_stapling_requested;
    bool ocsp_status_received;
    char alpn_protocol[256];
    char server_name[256];
    bool server_name_set;
    bool resuming;
    bool resume_requested;
    bool ticket_requested;
    bool ticket_supported;
    uint8_t client_ticket[256];
    size_t client_ticket_length;
    uint8_t session_id[32];
    size_t session_id_length;
    uint8_t resume_master_secret[48];
    uint16_t resume_cipher_suite;
    uint8_t resume_prf_hash;
    bool resume_use_extended_master_secret;
    bool rng_ready;
    bool heap_allocated;
    hrng_chacha20_context_t rng;

    htls_error_t error;
    uint16_t min_version;
    uint16_t max_version;

    uint16_t cipher_suite;
    uint16_t single_cipher_suite;
    const htls_cipher_suite_info_t *suite_info;
    size_t mac_key_length;
    uint8_t mac_hash;
    size_t enc_key_length;
    size_t fixed_iv_length;
    uint8_t tag_length;
    uint8_t prf_hash;

    uint8_t client_random[32];
    uint8_t server_random[32];
    uint8_t premaster_secret[66];
    size_t premaster_length;
    uint8_t master_secret[48];

    uint8_t read_enc_key[HTLS_MAX_KEY];
    uint8_t write_enc_key[HTLS_MAX_KEY];
    uint8_t read_iv[12];
    uint8_t write_iv[12];

    htls_protection_state_t protection;

    uint16_t ec_named_curve;
    uint8_t ec_private[66];
    htls_ec_public_state_t ec_public_state;

    uint8_t peer_client_key_type;
    htls_rsa_pss_info_t peer_client_pss;
    htls_client_peer_key_t peer_client_key;

    uint64_t read_sequence;
    uint64_t write_sequence;

    htls_peer_key_t peer_key;

    hsha2_sha256_context_t transcript_sha256;
    hsha2_sha384_context_t transcript_sha384;
    hsha2_sha512_context_t transcript_sha512;

    uint8_t *rx_buffer;
    size_t rx_capacity;
    size_t rx_length;

    uint8_t *tx_buffer;
    size_t tx_capacity;
    size_t tx_length;
    size_t tx_offset;

    uint8_t *handshake_buffer;
    size_t handshake_capacity;
    size_t handshake_length;

    uint8_t *message_buffer;
    size_t message_capacity;
    uint8_t iv_buffer[16];

    uint8_t *peer_leaf_certificate;
    size_t peer_leaf_certificate_length;
    uint8_t *peer_issuer_certificate;
    size_t peer_issuer_certificate_length;

    uint8_t *transcript_buffer;
    size_t transcript_capacity;
    size_t transcript_length;
    bool transcript_overflow;

    size_t total_size;
    size_t max_record_size;
    size_t peer_max_record_size;
    uint8_t peer_certificate_key_types;
    bool peer_record_size_limit_set;
    uint8_t peer_max_fragment_length_code;
    size_t max_handshake_size;

    size_t application_length;
    size_t application_offset;
};

static bool htls_context_apply_server_certificate(htls_context_t *context,const char *server_name);

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t offset;
    bool ok;
}   htls_reader_t;

typedef struct
{
    uint8_t *data;
    size_t capacity;
    size_t length;
    bool ok;
}   htls_writer_t;

#endif // __HTLS_INTERNAL_H__
