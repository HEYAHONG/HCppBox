/***************************************************************
 * Name:      virtio_crypto.h
 * Purpose:   声明virtio-crypto设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_CRYPTO_H__
#define __HS_COMMON_VIRTIO_DEVICE_CRYPTO_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES
#define HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES 4u
#endif
#ifndef HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE
#define HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE 65536u
#endif
#ifndef HS_COMMON_VIRTIO_CRYPTO_CTRL_BUF_SIZE
#define HS_COMMON_VIRTIO_CRYPTO_CTRL_BUF_SIZE 512u
#endif
#ifndef HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS
#define HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS 64u
#endif
#ifndef HS_COMMON_VIRTIO_CRYPTO_MAX_KEY_LEN
#define HS_COMMON_VIRTIO_CRYPTO_MAX_KEY_LEN 128u
#endif
#ifndef HS_COMMON_VIRTIO_CRYPTO_MAX_AUTH_KEY_LEN
#define HS_COMMON_VIRTIO_CRYPTO_MAX_AUTH_KEY_LEN 128u
#endif
#ifndef HS_COMMON_VIRTIO_CRYPTO_MAX_QUEUE_SIZE
#define HS_COMMON_VIRTIO_CRYPTO_MAX_QUEUE_SIZE 1024u
#endif

#define HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1 0u
#define HS_COMMON_VIRTIO_CRYPTO_F_CIPHER_STATELESS_MODE 1u
#define HS_COMMON_VIRTIO_CRYPTO_F_HASH_STATELESS_MODE 2u
#define HS_COMMON_VIRTIO_CRYPTO_F_MAC_STATELESS_MODE 3u
#define HS_COMMON_VIRTIO_CRYPTO_F_AEAD_STATELESS_MODE 4u
#define HS_COMMON_VIRTIO_CRYPTO_F_AKCIPHER_STATELESS_MODE 5u

#define HS_COMMON_VIRTIO_CRYPTO_OK 0
#define HS_COMMON_VIRTIO_CRYPTO_PENDING 0x7fffffff

#define VIRTIO_CRYPTO_OK 0
#define VIRTIO_CRYPTO_ERR 1
#define VIRTIO_CRYPTO_BADMSG 2
#define VIRTIO_CRYPTO_NOTSUPP 3
#define VIRTIO_CRYPTO_INVSESS 4
#define VIRTIO_CRYPTO_NOSPC 5
#define VIRTIO_CRYPTO_KEY_REJECTED 6
#define VIRTIO_CRYPTO_IPSEC_SA_SOFT_EXPIRY 7
#define VIRTIO_CRYPTO_MAX 8

#define HS_COMMON_VIRTIO_CRYPTO_SERVICE_CIPHER 0u
#define HS_COMMON_VIRTIO_CRYPTO_SERVICE_HASH 1u
#define HS_COMMON_VIRTIO_CRYPTO_SERVICE_MAC 2u
#define HS_COMMON_VIRTIO_CRYPTO_SERVICE_AEAD 3u
#define HS_COMMON_VIRTIO_CRYPTO_SERVICE_AKCIPHER 4u
#define HS_COMMON_VIRTIO_CRYPTO_SERVICE_IPSEC 5u

#define VIRTIO_CRYPTO_SERVICE_CIPHER 0u
#define VIRTIO_CRYPTO_SERVICE_HASH 1u
#define VIRTIO_CRYPTO_SERVICE_MAC 2u
#define VIRTIO_CRYPTO_SERVICE_AEAD 3u
#define VIRTIO_CRYPTO_SERVICE_AKCIPHER 4u
#define VIRTIO_CRYPTO_SERVICE_IPSEC 5u

#define VIRTIO_CRYPTO_NO_CIPHER 0u
#define VIRTIO_CRYPTO_CIPHER_ARC4 1u
#define VIRTIO_CRYPTO_CIPHER_AES_ECB 2u
#define VIRTIO_CRYPTO_CIPHER_AES_CBC 3u
#define VIRTIO_CRYPTO_CIPHER_AES_CTR 4u
#define VIRTIO_CRYPTO_CIPHER_DES_ECB 5u
#define VIRTIO_CRYPTO_CIPHER_DES_CBC 6u
#define VIRTIO_CRYPTO_CIPHER_3DES_ECB 7u
#define VIRTIO_CRYPTO_CIPHER_3DES_CBC 8u
#define VIRTIO_CRYPTO_CIPHER_3DES_CTR 9u
#define VIRTIO_CRYPTO_CIPHER_KASUMI_F8 10u
#define VIRTIO_CRYPTO_CIPHER_SNOW3G_UEA2 11u
#define VIRTIO_CRYPTO_CIPHER_AES_F8 12u
#define VIRTIO_CRYPTO_CIPHER_AES_XTS 13u
#define VIRTIO_CRYPTO_CIPHER_ZUC_EEA3 14u

#define VIRTIO_CRYPTO_NO_HASH 0u
#define VIRTIO_CRYPTO_HASH_MD5 1u
#define VIRTIO_CRYPTO_HASH_SHA1 2u
#define VIRTIO_CRYPTO_HASH_SHA_224 3u
#define VIRTIO_CRYPTO_HASH_SHA_256 4u
#define VIRTIO_CRYPTO_HASH_SHA_384 5u
#define VIRTIO_CRYPTO_HASH_SHA_512 6u
#define VIRTIO_CRYPTO_HASH_SHA3_224 7u
#define VIRTIO_CRYPTO_HASH_SHA3_256 8u
#define VIRTIO_CRYPTO_HASH_SHA3_384 9u
#define VIRTIO_CRYPTO_HASH_SHA3_512 10u
#define VIRTIO_CRYPTO_HASH_SHA3_SHAKE128 11u
#define VIRTIO_CRYPTO_HASH_SHA3_SHAKE256 12u

#define VIRTIO_CRYPTO_NO_MAC 0u
#define VIRTIO_CRYPTO_MAC_HMAC_MD5 1u
#define VIRTIO_CRYPTO_MAC_HMAC_SHA1 2u
#define VIRTIO_CRYPTO_MAC_HMAC_SHA_224 3u
#define VIRTIO_CRYPTO_MAC_HMAC_SHA_256 4u
#define VIRTIO_CRYPTO_MAC_HMAC_SHA_384 5u
#define VIRTIO_CRYPTO_MAC_HMAC_SHA_512 6u
#define VIRTIO_CRYPTO_MAC_CMAC_3DES 25u
#define VIRTIO_CRYPTO_MAC_CMAC_AES 26u
#define VIRTIO_CRYPTO_MAC_KASUMI_F9 27u
#define VIRTIO_CRYPTO_MAC_SNOW3G_UIA2 28u
#define VIRTIO_CRYPTO_MAC_GMAC_AES 41u
#define VIRTIO_CRYPTO_MAC_GMAC_TWOFISH 42u
#define VIRTIO_CRYPTO_MAC_CBCMAC_AES 49u
#define VIRTIO_CRYPTO_MAC_CBCMAC_KASUMI_F9 50u
#define VIRTIO_CRYPTO_MAC_XCBC_AES 53u
#define VIRTIO_CRYPTO_MAC_ZUC_EIA3 54u

#define VIRTIO_CRYPTO_NO_AEAD 0u
#define VIRTIO_CRYPTO_AEAD_GCM 1u
#define VIRTIO_CRYPTO_AEAD_CCM 2u
#define VIRTIO_CRYPTO_AEAD_CHACHA20_POLY1305 3u

#define VIRTIO_CRYPTO_NO_AKCIPHER 0u
#define VIRTIO_CRYPTO_AKCIPHER_RSA 1u
#define VIRTIO_CRYPTO_AKCIPHER_ECDSA 2u

#define VIRTIO_CRYPTO_OP_ENCRYPT 1u
#define VIRTIO_CRYPTO_OP_DECRYPT 2u
#define VIRTIO_CRYPTO_SYM_OP_NONE 0u
#define VIRTIO_CRYPTO_SYM_OP_CIPHER 1u
#define VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING 2u
#define VIRTIO_CRYPTO_SYM_ALG_CHAIN_ORDER_HASH_THEN_CIPHER 1u
#define VIRTIO_CRYPTO_SYM_ALG_CHAIN_ORDER_CIPHER_THEN_HASH 2u
#define VIRTIO_CRYPTO_SYM_HASH_MODE_PLAIN 1u
#define VIRTIO_CRYPTO_SYM_HASH_MODE_AUTH 2u
#define VIRTIO_CRYPTO_SYM_HASH_MODE_NESTED 3u

#define VIRTIO_CRYPTO_RSA_RAW_PADDING 0u
#define VIRTIO_CRYPTO_RSA_PKCS1_PADDING 1u
#define VIRTIO_CRYPTO_RSA_NO_HASH 0u
#define VIRTIO_CRYPTO_RSA_MD2 1u
#define VIRTIO_CRYPTO_RSA_MD3 2u
#define VIRTIO_CRYPTO_RSA_MD4 3u
#define VIRTIO_CRYPTO_RSA_MD5 4u
#define VIRTIO_CRYPTO_RSA_MD6 5u
#define VIRTIO_CRYPTO_RSA_SHA1 5u
#define VIRTIO_CRYPTO_RSA_SHA256 6u
#define VIRTIO_CRYPTO_RSA_SHA384 7u
#define VIRTIO_CRYPTO_RSA_SHA512 8u
#define VIRTIO_CRYPTO_RSA_SHA224 9u
#define VIRTIO_CRYPTO_CURVE_UNKNOWN 0u
#define VIRTIO_CRYPTO_CURVE_NIST_P192 1u
#define VIRTIO_CRYPTO_CURVE_NIST_P224 2u
#define VIRTIO_CRYPTO_CURVE_NIST_P256 3u
#define VIRTIO_CRYPTO_CURVE_NIST_P384 4u
#define VIRTIO_CRYPTO_CURVE_NIST_P521 5u
#define VIRTIO_CRYPTO_AKCIPHER_KEY_TYPE_PUBLIC 1u
#define VIRTIO_CRYPTO_AKCIPHER_KEY_TYPE_PRIVATE 2u
#define VIRTIO_CRYPTO_FLAG_SESSION_MODE 1u
#define VIRTIO_CRYPTO_OPCODE(service, op) (((service) << 8) | (op))

#define VIRTIO_CRYPTO_CIPHER_CREATE_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_CIPHER, 0x02)
#define VIRTIO_CRYPTO_CIPHER_DESTROY_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_CIPHER, 0x03)
#define VIRTIO_CRYPTO_HASH_CREATE_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_HASH, 0x02)
#define VIRTIO_CRYPTO_HASH_DESTROY_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_HASH, 0x03)
#define VIRTIO_CRYPTO_MAC_CREATE_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_MAC, 0x02)
#define VIRTIO_CRYPTO_MAC_DESTROY_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_MAC, 0x03)
#define VIRTIO_CRYPTO_AEAD_CREATE_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AEAD, 0x02)
#define VIRTIO_CRYPTO_AEAD_DESTROY_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AEAD, 0x03)
#define VIRTIO_CRYPTO_AKCIPHER_CREATE_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AKCIPHER, 0x04)
#define VIRTIO_CRYPTO_AKCIPHER_DESTROY_SESSION VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AKCIPHER, 0x05)
#define VIRTIO_CRYPTO_CIPHER_ENCRYPT VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_CIPHER, 0x00)
#define VIRTIO_CRYPTO_CIPHER_DECRYPT VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_CIPHER, 0x01)
#define VIRTIO_CRYPTO_HASH VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_HASH, 0x00)
#define VIRTIO_CRYPTO_MAC VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_MAC, 0x00)
#define VIRTIO_CRYPTO_AEAD_ENCRYPT VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AEAD, 0x00)
#define VIRTIO_CRYPTO_AEAD_DECRYPT VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AEAD, 0x01)
#define VIRTIO_CRYPTO_AKCIPHER_ENCRYPT VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AKCIPHER, 0x00)
#define VIRTIO_CRYPTO_AKCIPHER_DECRYPT VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AKCIPHER, 0x01)
#define VIRTIO_CRYPTO_AKCIPHER_SIGN VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AKCIPHER, 0x02)
#define VIRTIO_CRYPTO_AKCIPHER_VERIFY VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_AKCIPHER, 0x03)
#define VIRTIO_CRYPTO_IPSEC_OUTBOUND VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_IPSEC, 0x00)
#define VIRTIO_CRYPTO_IPSEC_INBOUND VIRTIO_CRYPTO_OPCODE(VIRTIO_CRYPTO_SERVICE_IPSEC, 0x01)

/* wire structs */
struct virtio_crypto_ctrl_header
{
    uint32_t opcode;
    uint32_t algo;
    uint32_t flag;
    uint32_t reserved;
};
struct virtio_crypto_op_header
{
    uint32_t opcode;
    uint32_t algo;
    uint64_t session_id;
    uint32_t flag;
    uint32_t padding;
};
struct virtio_crypto_inhdr { uint8_t status; };
struct virtio_crypto_create_session_input
{
    uint64_t session_id;
    uint32_t status;
    uint32_t padding;
};
struct virtio_crypto_destroy_session_input { uint8_t status; };
struct virtio_crypto_cipher_session_flf
{
    uint32_t algo;
    uint32_t key_len;
    uint32_t op;
    uint32_t padding;
};
struct virtio_crypto_alg_chain_session_flf
{
    uint32_t alg_chain_order;
    uint32_t hash_mode;
    struct virtio_crypto_cipher_session_flf cipher_hdr;
    uint8_t algo_flf[16];
    uint32_t aad_len;
    uint32_t padding;
};
struct virtio_crypto_sym_create_session_flf
{
    union
    {
        struct virtio_crypto_cipher_session_flf cipher;
        struct virtio_crypto_alg_chain_session_flf chain;
    } op_flf;
    uint32_t op_type;
    uint32_t padding;
};
struct virtio_crypto_hash_create_session_flf
{
    uint32_t algo;
    uint32_t hash_result_len;
};
struct virtio_crypto_mac_create_session_flf
{
    uint32_t algo;
    uint32_t hash_result_len;
    uint32_t auth_key_len;
    uint32_t padding;
};
struct virtio_crypto_aead_create_session_flf
{
    uint32_t algo;
    uint32_t key_len;
    uint32_t tag_len;
    uint32_t aad_len;
    uint32_t op;
    uint32_t padding;
};
struct virtio_crypto_akcipher_create_session_flf
{
    uint32_t algo;
    uint32_t key_type;
    uint32_t key_len;
    uint8_t algo_flf[44];
};
struct virtio_crypto_destroy_session_flf { uint64_t session_id; };
struct virtio_crypto_rsa_session_para
{
    uint32_t padding_algo;
    uint32_t hash_algo;
};
struct virtio_crypto_ecdsa_session_para { uint32_t curve_id; };

struct virtio_crypto_hash_data_flf
{
    uint32_t src_data_len;
    uint32_t hash_result_len;
};
struct virtio_crypto_hash_data_flf_stateless
{
    uint32_t algo;
    uint32_t src_data_len;
    uint32_t hash_result_len;
    uint32_t reserved;
};
struct virtio_crypto_mac_data_flf
{
    uint32_t src_data_len;
    uint32_t hash_result_len;
};
struct virtio_crypto_mac_data_flf_stateless
{
    uint32_t algo;
    uint32_t auth_key_len;
    uint32_t src_data_len;
    uint32_t hash_result_len;
};
struct virtio_crypto_cipher_data_flf
{
    uint32_t iv_len;
    uint32_t src_data_len;
    uint32_t dst_data_len;
    uint32_t padding;
};
struct virtio_crypto_alg_chain_data_flf
{
    uint32_t iv_len;
    uint32_t src_data_len;
    uint32_t dst_data_len;
    uint32_t cipher_start_src_offset;
    uint32_t len_to_cipher;
    uint32_t hash_start_src_offset;
    uint32_t len_to_hash;
    uint32_t aad_len;
    uint32_t hash_result_len;
    uint32_t reserved;
};
struct virtio_crypto_sym_data_flf
{
    uint8_t op_type_flf[40];
    uint32_t op_type;
    uint32_t padding;
};
struct virtio_crypto_cipher_data_flf_stateless
{
    uint32_t algo;
    uint32_t key_len;
    uint32_t op;
    uint32_t iv_len;
    uint32_t src_data_len;
    uint32_t dst_data_len;
};
struct virtio_crypto_alg_chain_data_flf_stateless
{
    uint32_t alg_chain_order;
    uint32_t aad_len;
    uint32_t cipher_algo;
    uint32_t cipher_key_len;
    uint32_t cipher_op;
    uint32_t hash_algo;
    uint32_t hash_auth_key_len;
    uint32_t hash_mode;
    uint32_t iv_len;
    uint32_t src_data_len;
    uint32_t dst_data_len;
    uint32_t cipher_start_src_offset;
    uint32_t len_to_cipher;
    uint32_t hash_start_src_offset;
    uint32_t len_to_hash;
    uint32_t outer_aad_len;
    uint32_t hash_result_len;
    uint32_t reserved;
};
struct virtio_crypto_sym_data_flf_stateless
{
    uint8_t op_type_flf[72];
    uint32_t op_type;
};
struct virtio_crypto_aead_data_flf
{
    uint32_t iv_len;
    uint32_t aad_len;
    uint32_t src_data_len;
    uint32_t dst_data_len;
    uint32_t tag_len;
    uint32_t reserved;
};
struct virtio_crypto_aead_data_flf_stateless
{
    uint32_t algo;
    uint32_t key_len;
    uint32_t op;
    uint32_t iv_len;
    uint32_t tag_len;
    uint32_t aad_len;
    uint32_t src_data_len;
    uint32_t dst_data_len;
};
struct virtio_crypto_akcipher_data_flf
{
    uint32_t src_data_len;
    uint32_t dst_data_len;
};
struct virtio_crypto_akcipher_data_flf_stateless
{
    uint32_t algo;
    uint32_t key_type;
    uint32_t key_len;
    uint32_t padding_algo;
    uint32_t hash_algo;
    uint32_t src_data_len;
    uint32_t dst_data_len;
};
struct virtio_crypto_ipsec_data_flf
{
    uint32_t src_data_len;
    uint32_t dst_data_len;
};

/* backend interface */
typedef struct hs_common_virtio_crypto_caps
{
    uint32_t services;
    uint32_t cipher_algo_l, cipher_algo_h;
    uint32_t hash_algo;
    uint32_t mac_algo_l, mac_algo_h;
    uint32_t aead_algo;
    uint32_t akcipher_algo;
    uint32_t max_dataqueues;
    uint32_t max_cipher_key_len;
    uint32_t max_auth_key_len;
    uint64_t max_size;
    uint32_t revision_1 : 1;
    uint32_t stateless_cipher : 1;
    uint32_t stateless_hash : 1;
    uint32_t stateless_mac : 1;
    uint32_t stateless_aead : 1;
    uint32_t stateless_akcipher : 1;
    uint32_t hw_ready : 1;
    uint32_t reserved : 25;
} hs_common_virtio_crypto_caps_t;

typedef struct hs_common_virtio_crypto_session_params
{
    uint32_t service, algo, op, sym_op_type, alg_chain_order, hash_mode;
    uint32_t hash_algo, hash_result_len, cipher_key_len, auth_key_len, aad_len, tag_len;
    uint32_t rsa_padding_algo, rsa_hash_algo, ec_curve_id, key_type;
} hs_common_virtio_crypto_session_params_t;

typedef struct hs_common_virtio_crypto_hash_args
{
    uint64_t token;
    void *ctx;
    uint32_t algo;
    uint8_t *out;
    uint32_t out_cap;
    uint32_t out_len;
    const uint8_t *src;
    uint32_t src_len;
} hs_common_virtio_crypto_hash_args_t;

typedef struct hs_common_virtio_crypto_mac_args
{
    uint64_t token;
    void *ctx;
    uint32_t algo;
    const uint8_t *auth_key;
    uint32_t auth_key_len;
    const uint8_t *src;
    uint32_t src_len;
    uint8_t *out;
    uint32_t out_cap;
    uint32_t out_len;
} hs_common_virtio_crypto_mac_args_t;

typedef struct hs_common_virtio_crypto_cipher_args
{
    uint64_t token;
    void *ctx;
    uint32_t algo, op, sym_op_type, alg_chain_order, hash_mode;
    const uint8_t *cipher_key;
    uint32_t cipher_key_len;
    const uint8_t *auth_key;
    uint32_t auth_key_len;
    uint32_t hash_algo, hash_result_len;
    const uint8_t *iv;
    uint32_t iv_len;
    const uint8_t *src;
    uint32_t src_len;
    const uint8_t *aad;
    uint32_t aad_len;
    uint32_t cipher_start_src_offset, len_to_cipher;
    uint32_t hash_start_src_offset, len_to_hash;
    uint8_t *dst;
    uint32_t dst_cap;
    uint32_t dst_len;
    uint8_t *hash_out;
    uint32_t hash_cap;
    uint32_t hash_len;
} hs_common_virtio_crypto_cipher_args_t;

typedef struct hs_common_virtio_crypto_aead_args
{
    uint64_t token;
    void *ctx;
    uint32_t algo, op, tag_len;
    const uint8_t *key;
    uint32_t key_len;
    const uint8_t *iv;
    uint32_t iv_len;
    const uint8_t *src;
    uint32_t src_len;
    const uint8_t *aad;
    uint32_t aad_len;
    uint8_t *dst;
    uint32_t dst_cap;
    uint32_t dst_len;
} hs_common_virtio_crypto_aead_args_t;

typedef struct hs_common_virtio_crypto_akcipher_args
{
    uint64_t token;
    void *ctx;
    uint32_t algo, key_type, opcode;
    const uint8_t *key;
    uint32_t key_len;
    uint32_t rsa_padding_algo, rsa_hash_algo, ec_curve_id;
    const uint8_t *src;
    uint32_t src_len;
    uint32_t verify_data_len;
    uint8_t *dst;
    uint32_t dst_cap;
    uint32_t dst_len;
} hs_common_virtio_crypto_akcipher_args_t;

typedef struct hs_common_virtio_crypto_t hs_common_virtio_crypto_t;
typedef struct hs_common_virtio_crypto_backend
{
    void *usr;
    hs_common_virtio_crypto_caps_t caps;
    uint32_t queue_size;
    int (*get_caps)(hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_caps_t *caps);

    int (*session_create)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx,
                          const hs_common_virtio_crypto_session_params_t *p,
                          const uint8_t *key, uint32_t key_len,
                          const uint8_t *auth_key, uint32_t auth_key_len,
                          uintptr_t *handle);
    int (*session_destroy)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, uintptr_t handle);

    int (*hash)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_hash_args_t *args);
    int (*mac)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_mac_args_t *args);
    int (*cipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_cipher_args_t *args);
    int (*aead)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_aead_args_t *args);
    int (*akcipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_akcipher_args_t *args);
    int (*ipsec)(hs_common_virtio_crypto_t *dev, uintptr_t session_or_resource,
                 const uint8_t *src, uint32_t src_len,
                 uint8_t *dst, uint32_t dst_cap, uint32_t *dst_len);

    int (*poll_completions)(hs_common_virtio_crypto_t *dev,
            void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t token, void *req_ctx, int status),
            hs_common_virtio_crypto_t *poll_ctx, uint32_t max);
    int (*is_ready)(hs_common_virtio_crypto_t *dev, uint32_t *ready);
    void (*cancel)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx);
    void (*reset)(hs_common_virtio_crypto_t *dev);
} hs_common_virtio_crypto_backend_t;


typedef struct hs_common_virtio_crypto_session
{
    uint32_t state; /* 0 free,1 pending,2 active */
    uint64_t session_id;
    uint32_t service, algo;
    uintptr_t backend_handle;
    hs_common_virtio_crypto_session_params_t params;
} hs_common_virtio_crypto_session_t;

typedef struct hs_common_virtio_crypto_slot
{
    hs_common_virtio_crypto_t *dev;
    uint32_t qidx;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t in_use : 1;
    uint32_t pending : 1;
    uint32_t completion_ready : 1;
    uint32_t is_control : 1;
    uint32_t reserved_bits : 28;
    int completion_status;
    uint32_t opcode;
    uint32_t service;
    uint32_t subop;
    uint32_t session_index;
    uint32_t session_index_valid;
    uint32_t session_reserved;
    uint64_t session_id;
    uint32_t req_algo;
    uint32_t req_flag;
    uintptr_t backend_handle;
    hs_common_virtio_crypto_session_params_t params;
    uint64_t out_capacity;
    uint32_t src_len;
    uint32_t dst_len;
    uint32_t hash_result_len;
    uint32_t total_out;
    uint32_t key_len;
    uint32_t auth_key_len;
    uint32_t iv_len;
    uint32_t aad_len;
    uint32_t mode_session;
    uint32_t stateless;
    uint32_t is_verify;
    uint32_t key_offset;
    uint32_t auth_offset;
    uint32_t iv_offset;
    uint32_t aad_offset;
    uint32_t src_offset;
    uint8_t flf[80];
    hs_common_virtio_crypto_hash_args_t hash_args;
    hs_common_virtio_crypto_mac_args_t mac_args;
    hs_common_virtio_crypto_cipher_args_t cipher_args;
    hs_common_virtio_crypto_aead_args_t aead_args;
    hs_common_virtio_crypto_akcipher_args_t akcipher_args;
} hs_common_virtio_crypto_slot_t;

struct hs_common_virtio_crypto_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_crypto_backend_t *backend;
    hs_common_virtio_crypto_caps_t caps;
    uint32_t max_dataqueues;
    uint32_t queue_size;
    uint32_t services_shown;
    uint32_t cipher_algo_l_shown, cipher_algo_h_shown;
    uint32_t hash_algo_shown;
    uint32_t mac_algo_l_shown, mac_algo_h_shown;
    uint32_t aead_algo_shown;
    uint32_t akcipher_algo_shown;
    uint32_t max_cipher_key_len_shown;
    uint32_t max_auth_key_len_shown;
    uint64_t max_size;
    uint32_t hw_ready;
    uint32_t hw_ready_pending;
    uint32_t hw_ready_pending_valid : 1;
    uint32_t data_active : 1;
    uint32_t data_owner_qidx;
    uint32_t reserved_flags : 30;
    hs_common_virtio_crypto_session_t sessions[HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS];
    hs_common_virtio_crypto_slot_t slots[HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u];
    uint8_t ctrl_buf[HS_COMMON_VIRTIO_CRYPTO_CTRL_BUF_SIZE];
    uint8_t data_in[HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE];
    uint8_t data_out[HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE];
    uint64_t next_token;
    uint64_t next_session_id;
    uint32_t rr_next;
};

typedef struct hs_common_virtio_crypto_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_crypto_runtime_t;

size_t hs_common_virtio_crypto_get_size(void);
hs_common_virtio_error_t hs_common_virtio_crypto_init(hs_common_virtio_crypto_t *dev,
        const hs_common_virtio_crypto_backend_t *backend,
        const hs_common_virtio_crypto_runtime_t *runtime);
void hs_common_virtio_crypto_deinit(hs_common_virtio_crypto_t *dev);
hs_common_virtio_error_t hs_common_virtio_crypto_loop(hs_common_virtio_crypto_t *dev);

void hs_common_virtio_crypto_set_hw_ready(hs_common_virtio_crypto_t *dev, bool ready);
void hs_common_virtio_crypto_set_hw_ready_locked(hs_common_virtio_crypto_t *dev,
        bool ready);
void hs_common_virtio_crypto_hw_ready_set(hs_common_virtio_crypto_t *dev, bool ready);
void hs_common_virtio_crypto_hw_ready_set_locked(hs_common_virtio_crypto_t *dev,
        bool ready);

/* 公开运行时/后端/协议结构辅助函数 */
void hs_common_virtio_crypto_runtime_init(hs_common_virtio_crypto_runtime_t *runtime);
void hs_common_virtio_crypto_runtime_set_io(hs_common_virtio_crypto_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_crypto_runtime_get_io(const hs_common_virtio_crypto_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_crypto_runtime_set_transport_version(
        hs_common_virtio_crypto_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_crypto_runtime_get_transport_version(
        const hs_common_virtio_crypto_runtime_t *runtime);

void hs_common_virtio_crypto_backend_init(hs_common_virtio_crypto_backend_t *backend);
void hs_common_virtio_crypto_backend_set_usr(hs_common_virtio_crypto_backend_t *backend,
        void *usr);
void *hs_common_virtio_crypto_backend_get_usr(
        const hs_common_virtio_crypto_backend_t *backend);
void hs_common_virtio_crypto_virtio_crypto_ctrl_header_init(struct virtio_crypto_ctrl_header *msg);
void hs_common_virtio_crypto_virtio_crypto_op_header_init(struct virtio_crypto_op_header *msg);
void hs_common_virtio_crypto_virtio_crypto_inhdr_init(struct virtio_crypto_inhdr *msg);
void hs_common_virtio_crypto_virtio_crypto_create_session_input_init(struct virtio_crypto_create_session_input *msg);
void hs_common_virtio_crypto_virtio_crypto_destroy_session_input_init(struct virtio_crypto_destroy_session_input *msg);
void hs_common_virtio_crypto_virtio_crypto_cipher_session_flf_init(struct virtio_crypto_cipher_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_alg_chain_session_flf_init(struct virtio_crypto_alg_chain_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_sym_create_session_flf_init(struct virtio_crypto_sym_create_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_hash_create_session_flf_init(struct virtio_crypto_hash_create_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_mac_create_session_flf_init(struct virtio_crypto_mac_create_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_aead_create_session_flf_init(struct virtio_crypto_aead_create_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_akcipher_create_session_flf_init(struct virtio_crypto_akcipher_create_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_destroy_session_flf_init(struct virtio_crypto_destroy_session_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_rsa_session_para_init(struct virtio_crypto_rsa_session_para *msg);
void hs_common_virtio_crypto_virtio_crypto_ecdsa_session_para_init(struct virtio_crypto_ecdsa_session_para *msg);
void hs_common_virtio_crypto_virtio_crypto_hash_data_flf_init(struct virtio_crypto_hash_data_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_hash_data_flf_stateless_init(struct virtio_crypto_hash_data_flf_stateless *msg);
void hs_common_virtio_crypto_virtio_crypto_mac_data_flf_init(struct virtio_crypto_mac_data_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_mac_data_flf_stateless_init(struct virtio_crypto_mac_data_flf_stateless *msg);
void hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_init(struct virtio_crypto_cipher_data_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_init(struct virtio_crypto_alg_chain_data_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_sym_data_flf_init(struct virtio_crypto_sym_data_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_stateless_init(struct virtio_crypto_cipher_data_flf_stateless *msg);
void hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_stateless_init(struct virtio_crypto_alg_chain_data_flf_stateless *msg);
void hs_common_virtio_crypto_virtio_crypto_sym_data_flf_stateless_init(struct virtio_crypto_sym_data_flf_stateless *msg);
void hs_common_virtio_crypto_virtio_crypto_aead_data_flf_init(struct virtio_crypto_aead_data_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_aead_data_flf_stateless_init(struct virtio_crypto_aead_data_flf_stateless *msg);
void hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_init(struct virtio_crypto_akcipher_data_flf *msg);
void hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_stateless_init(struct virtio_crypto_akcipher_data_flf_stateless *msg);
void hs_common_virtio_crypto_virtio_crypto_ipsec_data_flf_init(struct virtio_crypto_ipsec_data_flf *msg);

/* 公开结构辅助函数 */
void hs_common_virtio_crypto_caps_init(hs_common_virtio_crypto_caps_t *obj);
void hs_common_virtio_crypto_session_params_init(hs_common_virtio_crypto_session_params_t *obj);
void hs_common_virtio_crypto_hash_args_init(hs_common_virtio_crypto_hash_args_t *obj);
void hs_common_virtio_crypto_mac_args_init(hs_common_virtio_crypto_mac_args_t *obj);
void hs_common_virtio_crypto_cipher_args_init(hs_common_virtio_crypto_cipher_args_t *obj);
void hs_common_virtio_crypto_aead_args_init(hs_common_virtio_crypto_aead_args_t *obj);
void hs_common_virtio_crypto_akcipher_args_init(hs_common_virtio_crypto_akcipher_args_t *obj);
void hs_common_virtio_crypto_caps_set_services(hs_common_virtio_crypto_caps_t *obj, uint32_t services);
void hs_common_virtio_crypto_caps_get_services(const hs_common_virtio_crypto_caps_t *obj, uint32_t * services);
void hs_common_virtio_crypto_caps_set_algorithms(hs_common_virtio_crypto_caps_t *obj, uint32_t cipher_algo_l, uint32_t cipher_algo_h, uint32_t hash_algo, uint32_t mac_algo_l, uint32_t mac_algo_h, uint32_t aead_algo, uint32_t akcipher_algo);
void hs_common_virtio_crypto_caps_get_algorithms(const hs_common_virtio_crypto_caps_t *obj, uint32_t * cipher_algo_l, uint32_t * cipher_algo_h, uint32_t * hash_algo, uint32_t * mac_algo_l, uint32_t * mac_algo_h, uint32_t * aead_algo, uint32_t * akcipher_algo);
void hs_common_virtio_crypto_caps_set_limits(hs_common_virtio_crypto_caps_t *obj, uint32_t max_dataqueues, uint32_t max_cipher_key_len, uint32_t max_auth_key_len, uint64_t max_size);
void hs_common_virtio_crypto_caps_get_limits(const hs_common_virtio_crypto_caps_t *obj, uint32_t * max_dataqueues, uint32_t * max_cipher_key_len, uint32_t * max_auth_key_len, uint64_t * max_size);
void hs_common_virtio_crypto_caps_set_features(hs_common_virtio_crypto_caps_t *obj, bool revision_1, bool stateless_cipher, bool stateless_hash, bool stateless_mac, bool stateless_aead, bool stateless_akcipher, bool hw_ready);
void hs_common_virtio_crypto_caps_get_features(const hs_common_virtio_crypto_caps_t *obj, bool * revision_1, bool * stateless_cipher, bool * stateless_hash, bool * stateless_mac, bool * stateless_aead, bool * stateless_akcipher, bool * hw_ready);
void hs_common_virtio_crypto_session_params_set_service(hs_common_virtio_crypto_session_params_t *obj, uint32_t service, uint32_t algo, uint32_t op);
void hs_common_virtio_crypto_session_params_get_service(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * service, uint32_t * algo, uint32_t * op);
void hs_common_virtio_crypto_session_params_set_symmetric(hs_common_virtio_crypto_session_params_t *obj, uint32_t sym_op_type, uint32_t alg_chain_order, uint32_t hash_mode, uint32_t hash_algo, uint32_t hash_result_len, uint32_t cipher_key_len, uint32_t auth_key_len, uint32_t aad_len, uint32_t tag_len);
void hs_common_virtio_crypto_session_params_get_symmetric(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * sym_op_type, uint32_t * alg_chain_order, uint32_t * hash_mode, uint32_t * hash_algo, uint32_t * hash_result_len, uint32_t * cipher_key_len, uint32_t * auth_key_len, uint32_t * aad_len, uint32_t * tag_len);
void hs_common_virtio_crypto_session_params_set_asymmetric(hs_common_virtio_crypto_session_params_t *obj, uint32_t rsa_padding_algo, uint32_t rsa_hash_algo, uint32_t ec_curve_id, uint32_t key_type);
void hs_common_virtio_crypto_session_params_get_asymmetric(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * rsa_padding_algo, uint32_t * rsa_hash_algo, uint32_t * ec_curve_id, uint32_t * key_type);
void hs_common_virtio_crypto_hash_args_set_context(hs_common_virtio_crypto_hash_args_t *obj, uint64_t token, void * ctx);
void hs_common_virtio_crypto_hash_args_get_context(const hs_common_virtio_crypto_hash_args_t *obj, uint64_t * token, void ** ctx);
void hs_common_virtio_crypto_mac_args_set_context(hs_common_virtio_crypto_mac_args_t *obj, uint64_t token, void * ctx);
void hs_common_virtio_crypto_mac_args_get_context(const hs_common_virtio_crypto_mac_args_t *obj, uint64_t * token, void ** ctx);
void hs_common_virtio_crypto_cipher_args_set_context(hs_common_virtio_crypto_cipher_args_t *obj, uint64_t token, void * ctx);
void hs_common_virtio_crypto_cipher_args_get_context(const hs_common_virtio_crypto_cipher_args_t *obj, uint64_t * token, void ** ctx);
void hs_common_virtio_crypto_aead_args_set_context(hs_common_virtio_crypto_aead_args_t *obj, uint64_t token, void * ctx);
void hs_common_virtio_crypto_aead_args_get_context(const hs_common_virtio_crypto_aead_args_t *obj, uint64_t * token, void ** ctx);
void hs_common_virtio_crypto_akcipher_args_set_context(hs_common_virtio_crypto_akcipher_args_t *obj, uint64_t token, void * ctx);
void hs_common_virtio_crypto_akcipher_args_get_context(const hs_common_virtio_crypto_akcipher_args_t *obj, uint64_t * token, void ** ctx);
void hs_common_virtio_crypto_hash_args_set_request(hs_common_virtio_crypto_hash_args_t *obj, uint32_t algo, const uint8_t * src, uint32_t src_len);
void hs_common_virtio_crypto_hash_args_get_request(const hs_common_virtio_crypto_hash_args_t *obj, uint32_t * algo, const uint8_t ** src, uint32_t * src_len);
void hs_common_virtio_crypto_hash_args_set_output(hs_common_virtio_crypto_hash_args_t *obj, uint8_t * out, uint32_t out_cap, uint32_t out_len);
void hs_common_virtio_crypto_hash_args_get_output(const hs_common_virtio_crypto_hash_args_t *obj, uint8_t ** out, uint32_t * out_cap, uint32_t * out_len);
void hs_common_virtio_crypto_mac_args_set_algorithm(hs_common_virtio_crypto_mac_args_t *obj, uint32_t algo);
void hs_common_virtio_crypto_mac_args_get_algorithm(const hs_common_virtio_crypto_mac_args_t *obj, uint32_t * algo);
void hs_common_virtio_crypto_mac_args_set_auth_key(hs_common_virtio_crypto_mac_args_t *obj, const uint8_t * auth_key, uint32_t auth_key_len);
void hs_common_virtio_crypto_mac_args_get_auth_key(const hs_common_virtio_crypto_mac_args_t *obj, const uint8_t ** auth_key, uint32_t * auth_key_len);
void hs_common_virtio_crypto_mac_args_set_input(hs_common_virtio_crypto_mac_args_t *obj, const uint8_t * src, uint32_t src_len);
void hs_common_virtio_crypto_mac_args_get_input(const hs_common_virtio_crypto_mac_args_t *obj, const uint8_t ** src, uint32_t * src_len);
void hs_common_virtio_crypto_mac_args_set_output(hs_common_virtio_crypto_mac_args_t *obj, uint8_t * out, uint32_t out_cap, uint32_t out_len);
void hs_common_virtio_crypto_mac_args_get_output(const hs_common_virtio_crypto_mac_args_t *obj, uint8_t ** out, uint32_t * out_cap, uint32_t * out_len);
void hs_common_virtio_crypto_cipher_args_set_algorithm(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t algo, uint32_t op, uint32_t sym_op_type, uint32_t alg_chain_order, uint32_t hash_mode);
void hs_common_virtio_crypto_cipher_args_get_algorithm(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * algo, uint32_t * op, uint32_t * sym_op_type, uint32_t * alg_chain_order, uint32_t * hash_mode);
void hs_common_virtio_crypto_cipher_args_set_hash(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t hash_algo, uint32_t hash_result_len);
void hs_common_virtio_crypto_cipher_args_get_hash(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * hash_algo, uint32_t * hash_result_len);
void hs_common_virtio_crypto_cipher_args_set_cipher_key(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * cipher_key, uint32_t cipher_key_len);
void hs_common_virtio_crypto_cipher_args_get_cipher_key(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** cipher_key, uint32_t * cipher_key_len);
void hs_common_virtio_crypto_cipher_args_set_auth_key(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * auth_key, uint32_t auth_key_len);
void hs_common_virtio_crypto_cipher_args_get_auth_key(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** auth_key, uint32_t * auth_key_len);
void hs_common_virtio_crypto_cipher_args_set_iv(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * iv, uint32_t iv_len);
void hs_common_virtio_crypto_cipher_args_get_iv(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** iv, uint32_t * iv_len);
void hs_common_virtio_crypto_cipher_args_set_src(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * src, uint32_t src_len);
void hs_common_virtio_crypto_cipher_args_get_src(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** src, uint32_t * src_len);
void hs_common_virtio_crypto_cipher_args_set_aad(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * aad, uint32_t aad_len);
void hs_common_virtio_crypto_cipher_args_get_aad(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** aad, uint32_t * aad_len);
void hs_common_virtio_crypto_cipher_args_set_offsets(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t cipher_start_src_offset, uint32_t len_to_cipher, uint32_t hash_start_src_offset, uint32_t len_to_hash);
void hs_common_virtio_crypto_cipher_args_get_offsets(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * cipher_start_src_offset, uint32_t * len_to_cipher, uint32_t * hash_start_src_offset, uint32_t * len_to_hash);
void hs_common_virtio_crypto_cipher_args_set_output(hs_common_virtio_crypto_cipher_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len, uint8_t * hash_out, uint32_t hash_cap, uint32_t hash_len);
void hs_common_virtio_crypto_cipher_args_get_output(const hs_common_virtio_crypto_cipher_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len, uint8_t ** hash_out, uint32_t * hash_cap, uint32_t * hash_len);
void hs_common_virtio_crypto_aead_args_set_algorithm(hs_common_virtio_crypto_aead_args_t *obj, uint32_t algo, uint32_t op, uint32_t tag_len);
void hs_common_virtio_crypto_aead_args_get_algorithm(const hs_common_virtio_crypto_aead_args_t *obj, uint32_t * algo, uint32_t * op, uint32_t * tag_len);
void hs_common_virtio_crypto_aead_args_set_key(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * key, uint32_t key_len);
void hs_common_virtio_crypto_aead_args_get_key(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** key, uint32_t * key_len);
void hs_common_virtio_crypto_aead_args_set_iv(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * iv, uint32_t iv_len);
void hs_common_virtio_crypto_aead_args_get_iv(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** iv, uint32_t * iv_len);
void hs_common_virtio_crypto_aead_args_set_input(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * src, uint32_t src_len);
void hs_common_virtio_crypto_aead_args_get_input(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** src, uint32_t * src_len);
void hs_common_virtio_crypto_aead_args_set_aad(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * aad, uint32_t aad_len);
void hs_common_virtio_crypto_aead_args_get_aad(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** aad, uint32_t * aad_len);
void hs_common_virtio_crypto_aead_args_set_output(hs_common_virtio_crypto_aead_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len);
void hs_common_virtio_crypto_aead_args_get_output(const hs_common_virtio_crypto_aead_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len);
void hs_common_virtio_crypto_akcipher_args_set_algorithm(hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t algo, uint32_t key_type, uint32_t opcode);
void hs_common_virtio_crypto_akcipher_args_get_algorithm(const hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t * algo, uint32_t * key_type, uint32_t * opcode);
void hs_common_virtio_crypto_akcipher_args_set_key(hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t * key, uint32_t key_len);
void hs_common_virtio_crypto_akcipher_args_get_key(const hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t ** key, uint32_t * key_len);
void hs_common_virtio_crypto_akcipher_args_set_params(hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t rsa_padding_algo, uint32_t rsa_hash_algo, uint32_t ec_curve_id);
void hs_common_virtio_crypto_akcipher_args_get_params(const hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t * rsa_padding_algo, uint32_t * rsa_hash_algo, uint32_t * ec_curve_id);
void hs_common_virtio_crypto_akcipher_args_set_input(hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t * src, uint32_t src_len, uint32_t verify_data_len);
void hs_common_virtio_crypto_akcipher_args_get_input(const hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t ** src, uint32_t * src_len, uint32_t * verify_data_len);
void hs_common_virtio_crypto_akcipher_args_set_output(hs_common_virtio_crypto_akcipher_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len);
void hs_common_virtio_crypto_akcipher_args_get_output(const hs_common_virtio_crypto_akcipher_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len);

void hs_common_virtio_crypto_backend_set_caps_ready(
        hs_common_virtio_crypto_backend_t *backend,
        const hs_common_virtio_crypto_caps_t *caps, uint32_t queue_size,
        int (*get_caps)(hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_caps_t *caps),
        int (*is_ready)(hs_common_virtio_crypto_t *dev, uint32_t *ready));
void hs_common_virtio_crypto_backend_get_caps_ready(
        const hs_common_virtio_crypto_backend_t *backend,
        hs_common_virtio_crypto_caps_t *caps, uint32_t *queue_size,
        int (**get_caps)(hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_caps_t *caps),
        int (**is_ready)(hs_common_virtio_crypto_t *dev, uint32_t *ready));
void hs_common_virtio_crypto_backend_set_session_callbacks(
        hs_common_virtio_crypto_backend_t *backend,
        int (*session_create)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, const hs_common_virtio_crypto_session_params_t *p, const uint8_t *key, uint32_t key_len, const uint8_t *auth_key, uint32_t auth_key_len, uintptr_t *handle),
        int (*session_destroy)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, uintptr_t handle));
void hs_common_virtio_crypto_backend_get_session_callbacks(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**session_create)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, const hs_common_virtio_crypto_session_params_t *p, const uint8_t *key, uint32_t key_len, const uint8_t *auth_key, uint32_t auth_key_len, uintptr_t *handle),
        int (**session_destroy)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, uintptr_t handle));
void hs_common_virtio_crypto_backend_set_hash_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*hash)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_hash_args_t *args));
void hs_common_virtio_crypto_backend_get_hash_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**hash)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_hash_args_t *args));
void hs_common_virtio_crypto_backend_set_mac_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*mac)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_mac_args_t *args));
void hs_common_virtio_crypto_backend_get_mac_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**mac)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_mac_args_t *args));
void hs_common_virtio_crypto_backend_set_cipher_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*cipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_cipher_args_t *args));
void hs_common_virtio_crypto_backend_get_cipher_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**cipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_cipher_args_t *args));
void hs_common_virtio_crypto_backend_set_aead_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*aead)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_aead_args_t *args));
void hs_common_virtio_crypto_backend_get_aead_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**aead)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_aead_args_t *args));
void hs_common_virtio_crypto_backend_set_akcipher_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*akcipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_akcipher_args_t *args));
void hs_common_virtio_crypto_backend_get_akcipher_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**akcipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_akcipher_args_t *args));
void hs_common_virtio_crypto_backend_set_ipsec_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*ipsec)(hs_common_virtio_crypto_t *dev, uintptr_t session_or_resource, const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, uint32_t *dst_len));
void hs_common_virtio_crypto_backend_get_ipsec_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**ipsec)(hs_common_virtio_crypto_t *dev, uintptr_t session_or_resource, const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, uint32_t *dst_len));
void hs_common_virtio_crypto_backend_set_completion_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_crypto_t *dev, void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_crypto_t *poll_ctx, uint32_t max));
void hs_common_virtio_crypto_backend_get_completion_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_crypto_t *dev, void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_crypto_t *poll_ctx, uint32_t max));
void hs_common_virtio_crypto_backend_set_lifecycle_callbacks(
        hs_common_virtio_crypto_backend_t *backend,
        void (*cancel)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_crypto_t *dev));
void hs_common_virtio_crypto_backend_get_lifecycle_callbacks(
        const hs_common_virtio_crypto_backend_t *backend,
        void (**cancel)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_crypto_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_CRYPTO_H__
