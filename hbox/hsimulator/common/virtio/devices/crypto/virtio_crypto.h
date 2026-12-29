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

/** \brief 返回加密设备结构体大小（字节）
 *
 * \return 返回设备状态结构体大小（字节）
 */
size_t hs_common_virtio_crypto_get_size(void);
/** \brief 初始化加密设备并绑定后端与运行时配置
 *
 * \param dev 待初始化的加密设备对象指针，不可为 NULL
 * \param backend 后端配置结构体指针，不可为 NULL，设备保存其地址
 * \param runtime 运行时配置结构体指针，不可为 NULL（含 mem/lock/irq/transport_version）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效或版本/后端能力错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_crypto_init(hs_common_virtio_crypto_t *dev,
        const hs_common_virtio_crypto_backend_t *backend,
        const hs_common_virtio_crypto_runtime_t *runtime);
/** \brief 反初始化加密设备
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_deinit(hs_common_virtio_crypto_t *dev);
/** \brief 轮询并推进加密设备队列、完成与就绪状态
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；队列/设备错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_crypto_loop(hs_common_virtio_crypto_t *dev);

/** \brief 设置加密后端硬件就绪状态（自锁公共包装）
 *
 * \param dev 加密设备对象指针；可为 NULL（为空时忽略本次操作）
 * \param ready 硬件就绪状态（true 就绪，false 未就绪）
 */
void hs_common_virtio_crypto_set_hw_ready(hs_common_virtio_crypto_t *dev, bool ready);
/** \brief 设置加密后端硬件就绪状态（调用者需持有设备锁）
 *
 * \param dev 加密设备对象指针，调用者需持锁；可为 NULL（为空时忽略本次操作）
 * \param ready 硬件就绪状态（true 就绪，false 未就绪）
 */
void hs_common_virtio_crypto_set_hw_ready_locked(hs_common_virtio_crypto_t *dev,
        bool ready);
/** \brief 设置加密后端硬件就绪状态（hw_ready_set 别名，自锁）
 *
 * \param dev 加密设备对象指针；可为 NULL（为空时忽略本次操作）
 * \param ready 硬件就绪状态（true 就绪，false 未就绪）
 */
void hs_common_virtio_crypto_hw_ready_set(hs_common_virtio_crypto_t *dev, bool ready);
/** \brief 设置加密后端硬件就绪状态（hw_ready_set 别名，调用者需持锁）
 *
 * \param dev 加密设备对象指针，调用者需持锁；可为 NULL（为空时忽略本次操作）
 * \param ready 硬件就绪状态（true 就绪，false 未就绪）
 */
void hs_common_virtio_crypto_hw_ready_set_locked(hs_common_virtio_crypto_t *dev,
        bool ready);

/* 公开运行时/后端/协议结构辅助函数 */
/** \brief 初始化 加密（crypto） 运行时配置结构体（清零并默认 transport_version=V3）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_runtime_init(hs_common_virtio_crypto_runtime_t *runtime);
/** \brief 设置 加密（crypto） 运行时 I/O 配置（guest 内存、锁、IRQ 与 IRQ 用户数据同组设置）
 *
 * \param runtime 指向待设置运行时配置的指针；为 NULL 时忽略本次操作
 * \param mem 输入 guest 内存访问接口指针；可为 NULL（为空时清零 mem 配置）
 * \param lock 输入设备锁接口指针；可为 NULL（为空时清零 lock 配置）
 * \param irq 输入 IRQ 回调函数指针；可为 NULL（表示不使用中断）
 * \param irq_usr 输入 IRQ 用户上下文指针；可为 NULL
 */
void hs_common_virtio_crypto_runtime_set_io(hs_common_virtio_crypto_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 加密（crypto） 运行时 I/O 配置
 *
 * \param runtime 运行时配置只读指针；可为 NULL（为空时输出默认值）
 * \param mem 输出 guest 内存接口；可为 NULL（为空时忽略）
 * \param lock 输出设备锁接口；可为 NULL（为空时忽略）
 * \param irq 输出 IRQ 回调函数指针；可为 NULL（为空时忽略）
 * \param irq_usr 输出 IRQ 用户上下文指针；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_runtime_get_io(const hs_common_virtio_crypto_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 加密（crypto） 运行时传输版本（独立于 I/O 配置）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 * \param transport_version 输入传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_2/3）
 */
void hs_common_virtio_crypto_runtime_set_transport_version(
        hs_common_virtio_crypto_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 加密（crypto） 运行时传输版本
 *
 * \param runtime 运行时配置结构体只读指针；可为 NULL（返回 0）
 *
 * \return 返回配置的 transport_version；runtime 为 NULL 时返回 0
 */
uint32_t hs_common_virtio_crypto_runtime_get_transport_version(
        const hs_common_virtio_crypto_runtime_t *runtime);

/** \brief 初始化 加密（crypto） 后端配置结构体（清零所有字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_backend_init(hs_common_virtio_crypto_backend_t *backend);
/** \brief 设置 加密（crypto） 后端用户数据指针（独立字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param usr 输入后端用户数据指针；可为 NULL
 */
void hs_common_virtio_crypto_backend_set_usr(hs_common_virtio_crypto_backend_t *backend,
        void *usr);
void *hs_common_virtio_crypto_backend_get_usr(
        const hs_common_virtio_crypto_backend_t *backend);
/** \brief 清零并初始化 virtio_crypto_ctrl_header 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_ctrl_header_init(struct virtio_crypto_ctrl_header *msg);
/** \brief 清零并初始化 virtio_crypto_op_header 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_op_header_init(struct virtio_crypto_op_header *msg);
/** \brief 清零并初始化 virtio_crypto_inhdr 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_inhdr_init(struct virtio_crypto_inhdr *msg);
/** \brief 清零并初始化 virtio_crypto_create_session_input 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_create_session_input_init(struct virtio_crypto_create_session_input *msg);
/** \brief 清零并初始化 virtio_crypto_destroy_session_input 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_destroy_session_input_init(struct virtio_crypto_destroy_session_input *msg);
/** \brief 清零并初始化 virtio_crypto_cipher_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_cipher_session_flf_init(struct virtio_crypto_cipher_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_alg_chain_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_alg_chain_session_flf_init(struct virtio_crypto_alg_chain_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_sym_create_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_sym_create_session_flf_init(struct virtio_crypto_sym_create_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_hash_create_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_hash_create_session_flf_init(struct virtio_crypto_hash_create_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_mac_create_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_mac_create_session_flf_init(struct virtio_crypto_mac_create_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_aead_create_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_aead_create_session_flf_init(struct virtio_crypto_aead_create_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_akcipher_create_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_akcipher_create_session_flf_init(struct virtio_crypto_akcipher_create_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_destroy_session_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_destroy_session_flf_init(struct virtio_crypto_destroy_session_flf *msg);
/** \brief 清零并初始化 virtio_crypto_rsa_session_para 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_rsa_session_para_init(struct virtio_crypto_rsa_session_para *msg);
/** \brief 清零并初始化 virtio_crypto_ecdsa_session_para 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_ecdsa_session_para_init(struct virtio_crypto_ecdsa_session_para *msg);
/** \brief 清零并初始化 virtio_crypto_hash_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_hash_data_flf_init(struct virtio_crypto_hash_data_flf *msg);
/** \brief 清零并初始化 virtio_crypto_hash_data_flf_stateless 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_hash_data_flf_stateless_init(struct virtio_crypto_hash_data_flf_stateless *msg);
/** \brief 清零并初始化 virtio_crypto_mac_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_mac_data_flf_init(struct virtio_crypto_mac_data_flf *msg);
/** \brief 清零并初始化 virtio_crypto_mac_data_flf_stateless 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_mac_data_flf_stateless_init(struct virtio_crypto_mac_data_flf_stateless *msg);
/** \brief 清零并初始化 virtio_crypto_cipher_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_init(struct virtio_crypto_cipher_data_flf *msg);
/** \brief 清零并初始化 virtio_crypto_alg_chain_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_init(struct virtio_crypto_alg_chain_data_flf *msg);
/** \brief 清零并初始化 virtio_crypto_sym_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_sym_data_flf_init(struct virtio_crypto_sym_data_flf *msg);
/** \brief 清零并初始化 virtio_crypto_cipher_data_flf_stateless 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_stateless_init(struct virtio_crypto_cipher_data_flf_stateless *msg);
/** \brief 清零并初始化 virtio_crypto_alg_chain_data_flf_stateless 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_stateless_init(struct virtio_crypto_alg_chain_data_flf_stateless *msg);
/** \brief 清零并初始化 virtio_crypto_sym_data_flf_stateless 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_sym_data_flf_stateless_init(struct virtio_crypto_sym_data_flf_stateless *msg);
/** \brief 清零并初始化 virtio_crypto_aead_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_aead_data_flf_init(struct virtio_crypto_aead_data_flf *msg);
/** \brief 清零并初始化 virtio_crypto_aead_data_flf_stateless 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_aead_data_flf_stateless_init(struct virtio_crypto_aead_data_flf_stateless *msg);
/** \brief 清零并初始化 virtio_crypto_akcipher_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_init(struct virtio_crypto_akcipher_data_flf *msg);
/** \brief 清零并初始化 virtio_crypto_akcipher_data_flf_stateless 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_stateless_init(struct virtio_crypto_akcipher_data_flf_stateless *msg);
/** \brief 清零并初始化 virtio_crypto_ipsec_data_flf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_crypto_virtio_crypto_ipsec_data_flf_init(struct virtio_crypto_ipsec_data_flf *msg);

/* 公开结构辅助函数 */
/** \brief 初始化 加密（crypto） 能力配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_caps_init(hs_common_virtio_crypto_caps_t *obj);
/** \brief 初始化 加密（crypto） 会话参数结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_session_params_init(hs_common_virtio_crypto_session_params_t *obj);
/** \brief 初始化 加密（crypto） 哈希参数结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_hash_args_init(hs_common_virtio_crypto_hash_args_t *obj);
/** \brief 初始化 加密（crypto） MAC 参数结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_mac_args_init(hs_common_virtio_crypto_mac_args_t *obj);
/** \brief 初始化 加密（crypto） 对称加密参数结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_cipher_args_init(hs_common_virtio_crypto_cipher_args_t *obj);
/** \brief 初始化 加密（crypto） AEAD 参数结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_aead_args_init(hs_common_virtio_crypto_aead_args_t *obj);
/** \brief 初始化 加密（crypto） 非对称加密参数结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_crypto_akcipher_args_init(hs_common_virtio_crypto_akcipher_args_t *obj);
/** \brief 设置 加密（crypto） 能力配置的服务位掩码字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param services 输入支持的服务位掩码
 */
void hs_common_virtio_crypto_caps_set_services(hs_common_virtio_crypto_caps_t *obj, uint32_t services);
/** \brief 获取 加密（crypto） 能力配置的服务位掩码字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param services 输出支持的服务位掩码；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_caps_get_services(const hs_common_virtio_crypto_caps_t *obj, uint32_t * services);
/** \brief 设置 加密（crypto） 能力配置的算法掩码字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param cipher_algo_l 输入低 32 位对称算法支持掩码
 * \param cipher_algo_h 输入高 32 位对称算法支持掩码
 * \param hash_algo 输入哈希算法支持掩码
 * \param mac_algo_l 输入低 32 位 MAC 算法支持掩码
 * \param mac_algo_h 输入高 32 位 MAC 算法支持掩码
 * \param aead_algo 输入AEAD 算法支持掩码
 * \param akcipher_algo 输入非对称算法支持掩码
 */
void hs_common_virtio_crypto_caps_set_algorithms(hs_common_virtio_crypto_caps_t *obj, uint32_t cipher_algo_l, uint32_t cipher_algo_h, uint32_t hash_algo, uint32_t mac_algo_l, uint32_t mac_algo_h, uint32_t aead_algo, uint32_t akcipher_algo);
/** \brief 获取 加密（crypto） 能力配置的算法掩码字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param cipher_algo_l 输出低 32 位对称算法支持掩码；可为 NULL（为空时忽略）
 * \param cipher_algo_h 输出高 32 位对称算法支持掩码；可为 NULL（为空时忽略）
 * \param hash_algo 输出哈希算法支持掩码；可为 NULL（为空时忽略）
 * \param mac_algo_l 输出低 32 位 MAC 算法支持掩码；可为 NULL（为空时忽略）
 * \param mac_algo_h 输出高 32 位 MAC 算法支持掩码；可为 NULL（为空时忽略）
 * \param aead_algo 输出AEAD 算法支持掩码；可为 NULL（为空时忽略）
 * \param akcipher_algo 输出非对称算法支持掩码；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_caps_get_algorithms(const hs_common_virtio_crypto_caps_t *obj, uint32_t * cipher_algo_l, uint32_t * cipher_algo_h, uint32_t * hash_algo, uint32_t * mac_algo_l, uint32_t * mac_algo_h, uint32_t * aead_algo, uint32_t * akcipher_algo);
/** \brief 设置 加密（crypto） 能力配置的上限参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param max_dataqueues 输入最大数据队列数
 * \param max_cipher_key_len 输入最大加密密钥长度（字节）
 * \param max_auth_key_len 输入最大认证密钥长度（字节）
 * \param max_size 输入最大数据长度（字节）
 */
void hs_common_virtio_crypto_caps_set_limits(hs_common_virtio_crypto_caps_t *obj, uint32_t max_dataqueues, uint32_t max_cipher_key_len, uint32_t max_auth_key_len, uint64_t max_size);
/** \brief 获取 加密（crypto） 能力配置的上限参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param max_dataqueues 输出最大数据队列数；可为 NULL（为空时忽略）
 * \param max_cipher_key_len 输出最大加密密钥长度（字节）；可为 NULL（为空时忽略）
 * \param max_auth_key_len 输出最大认证密钥长度（字节）；可为 NULL（为空时忽略）
 * \param max_size 输出最大数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_caps_get_limits(const hs_common_virtio_crypto_caps_t *obj, uint32_t * max_dataqueues, uint32_t * max_cipher_key_len, uint32_t * max_auth_key_len, uint64_t * max_size);
/** \brief 设置 加密（crypto） 能力配置的特性位字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param revision_1 输入是否支持 REVISION_1（布尔值）
 * \param stateless_cipher 输入是否支持无状态对称算法（布尔值）
 * \param stateless_hash 输入是否支持无状态哈希（布尔值）
 * \param stateless_mac 输入是否支持无状态 MAC（布尔值）
 * \param stateless_aead 输入是否支持无状态 AEAD（布尔值）
 * \param stateless_akcipher 输入是否支持无状态非对称算法（布尔值）
 * \param hw_ready 输入硬件是否就绪（布尔值）
 */
void hs_common_virtio_crypto_caps_set_features(hs_common_virtio_crypto_caps_t *obj, bool revision_1, bool stateless_cipher, bool stateless_hash, bool stateless_mac, bool stateless_aead, bool stateless_akcipher, bool hw_ready);
/** \brief 获取 加密（crypto） 能力配置的特性位字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param revision_1 输出是否支持 REVISION_1；可为 NULL（为空时忽略）
 * \param stateless_cipher 输出是否支持无状态对称算法；可为 NULL（为空时忽略）
 * \param stateless_hash 输出是否支持无状态哈希；可为 NULL（为空时忽略）
 * \param stateless_mac 输出是否支持无状态 MAC；可为 NULL（为空时忽略）
 * \param stateless_aead 输出是否支持无状态 AEAD；可为 NULL（为空时忽略）
 * \param stateless_akcipher 输出是否支持无状态非对称算法；可为 NULL（为空时忽略）
 * \param hw_ready 输出硬件是否就绪；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_caps_get_features(const hs_common_virtio_crypto_caps_t *obj, bool * revision_1, bool * stateless_cipher, bool * stateless_hash, bool * stateless_mac, bool * stateless_aead, bool * stateless_akcipher, bool * hw_ready);
/** \brief 设置 加密（crypto） 会话参数的服务/算法/操作字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param service 输入服务类型
 * \param algo 输入算法编号
 * \param op 输入操作类型
 */
void hs_common_virtio_crypto_session_params_set_service(hs_common_virtio_crypto_session_params_t *obj, uint32_t service, uint32_t algo, uint32_t op);
/** \brief 获取 加密（crypto） 会话参数的服务/算法/操作字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param service 输出服务类型；可为 NULL（为空时忽略）
 * \param algo 输出算法编号；可为 NULL（为空时忽略）
 * \param op 输出操作类型；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_session_params_get_service(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * service, uint32_t * algo, uint32_t * op);
/** \brief 设置 加密（crypto） 会话参数的对称算法参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param sym_op_type 输入对称操作类型
 * \param alg_chain_order 输入算法链顺序
 * \param hash_mode 输入哈希模式
 * \param hash_algo 输入哈希算法支持掩码
 * \param hash_result_len 输入哈希结果长度（字节）
 * \param cipher_key_len 输入对称密钥长度（字节）
 * \param auth_key_len 输入认证密钥长度（字节）
 * \param aad_len 输入附加认证数据长度（字节）
 * \param tag_len 输入认证标签长度（字节）
 */
void hs_common_virtio_crypto_session_params_set_symmetric(hs_common_virtio_crypto_session_params_t *obj, uint32_t sym_op_type, uint32_t alg_chain_order, uint32_t hash_mode, uint32_t hash_algo, uint32_t hash_result_len, uint32_t cipher_key_len, uint32_t auth_key_len, uint32_t aad_len, uint32_t tag_len);
/** \brief 获取 加密（crypto） 会话参数的对称算法参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param sym_op_type 输出对称操作类型；可为 NULL（为空时忽略）
 * \param alg_chain_order 输出算法链顺序；可为 NULL（为空时忽略）
 * \param hash_mode 输出哈希模式；可为 NULL（为空时忽略）
 * \param hash_algo 输出哈希算法支持掩码；可为 NULL（为空时忽略）
 * \param hash_result_len 输出哈希结果长度（字节）；可为 NULL（为空时忽略）
 * \param cipher_key_len 输出对称密钥长度（字节）；可为 NULL（为空时忽略）
 * \param auth_key_len 输出认证密钥长度（字节）；可为 NULL（为空时忽略）
 * \param aad_len 输出附加认证数据长度（字节）；可为 NULL（为空时忽略）
 * \param tag_len 输出认证标签长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_session_params_get_symmetric(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * sym_op_type, uint32_t * alg_chain_order, uint32_t * hash_mode, uint32_t * hash_algo, uint32_t * hash_result_len, uint32_t * cipher_key_len, uint32_t * auth_key_len, uint32_t * aad_len, uint32_t * tag_len);
/** \brief 设置 加密（crypto） 会话参数的非对称算法参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param rsa_padding_algo 输入RSA 填充算法
 * \param rsa_hash_algo 输入RSA 哈希算法
 * \param ec_curve_id 输入椭圆曲线编号
 * \param key_type 输入密钥类型
 */
void hs_common_virtio_crypto_session_params_set_asymmetric(hs_common_virtio_crypto_session_params_t *obj, uint32_t rsa_padding_algo, uint32_t rsa_hash_algo, uint32_t ec_curve_id, uint32_t key_type);
/** \brief 获取 加密（crypto） 会话参数的非对称算法参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param rsa_padding_algo 输出RSA 填充算法；可为 NULL（为空时忽略）
 * \param rsa_hash_algo 输出RSA 哈希算法；可为 NULL（为空时忽略）
 * \param ec_curve_id 输出椭圆曲线编号；可为 NULL（为空时忽略）
 * \param key_type 输出密钥类型；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_session_params_get_asymmetric(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * rsa_padding_algo, uint32_t * rsa_hash_algo, uint32_t * ec_curve_id, uint32_t * key_type);
/** \brief 设置 加密（crypto） 哈希参数的token 与 ctx 上下文字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param token 输入异步请求令牌（按值传递，用于完成/取消与 stale 校验）
 * \param ctx 输入/输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（按函数约定处理）
 */
void hs_common_virtio_crypto_hash_args_set_context(hs_common_virtio_crypto_hash_args_t *obj, uint64_t token, void * ctx);
/** \brief 获取 加密（crypto） 哈希参数的token 与 ctx 上下文字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param token 输出异步请求令牌（按值传递，用于完成/取消与 stale 校验）；可为 NULL（为空时忽略）
 * \param ctx 输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_hash_args_get_context(const hs_common_virtio_crypto_hash_args_t *obj, uint64_t * token, void ** ctx);
/** \brief 设置 加密（crypto） MAC 参数的token 与 ctx 上下文字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param token 输入异步请求令牌（按值传递，用于完成/取消与 stale 校验）
 * \param ctx 输入/输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（按函数约定处理）
 */
void hs_common_virtio_crypto_mac_args_set_context(hs_common_virtio_crypto_mac_args_t *obj, uint64_t token, void * ctx);
/** \brief 获取 加密（crypto） MAC 参数的token 与 ctx 上下文字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param token 输出异步请求令牌（按值传递，用于完成/取消与 stale 校验）；可为 NULL（为空时忽略）
 * \param ctx 输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_mac_args_get_context(const hs_common_virtio_crypto_mac_args_t *obj, uint64_t * token, void ** ctx);
/** \brief 设置 加密（crypto） 对称加密参数的token 与 ctx 上下文字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param token 输入异步请求令牌（按值传递，用于完成/取消与 stale 校验）
 * \param ctx 输入/输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（按函数约定处理）
 */
void hs_common_virtio_crypto_cipher_args_set_context(hs_common_virtio_crypto_cipher_args_t *obj, uint64_t token, void * ctx);
/** \brief 获取 加密（crypto） 对称加密参数的token 与 ctx 上下文字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param token 输出异步请求令牌（按值传递，用于完成/取消与 stale 校验）；可为 NULL（为空时忽略）
 * \param ctx 输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_context(const hs_common_virtio_crypto_cipher_args_t *obj, uint64_t * token, void ** ctx);
/** \brief 设置 加密（crypto） AEAD 参数的token 与 ctx 上下文字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param token 输入异步请求令牌（按值传递，用于完成/取消与 stale 校验）
 * \param ctx 输入/输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（按函数约定处理）
 */
void hs_common_virtio_crypto_aead_args_set_context(hs_common_virtio_crypto_aead_args_t *obj, uint64_t token, void * ctx);
/** \brief 获取 加密（crypto） AEAD 参数的token 与 ctx 上下文字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param token 输出异步请求令牌（按值传递，用于完成/取消与 stale 校验）；可为 NULL（为空时忽略）
 * \param ctx 输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_aead_args_get_context(const hs_common_virtio_crypto_aead_args_t *obj, uint64_t * token, void ** ctx);
/** \brief 设置 加密（crypto） 非对称加密参数的token 与 ctx 上下文字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param token 输入异步请求令牌（按值传递，用于完成/取消与 stale 校验）
 * \param ctx 输入/输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（按函数约定处理）
 */
void hs_common_virtio_crypto_akcipher_args_set_context(hs_common_virtio_crypto_akcipher_args_t *obj, uint64_t token, void * ctx);
/** \brief 获取 加密（crypto） 非对称加密参数的token 与 ctx 上下文字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param token 输出异步请求令牌（按值传递，用于完成/取消与 stale 校验）；可为 NULL（为空时忽略）
 * \param ctx 输出设备/请求上下文指针（用于异步完成校验）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_akcipher_args_get_context(const hs_common_virtio_crypto_akcipher_args_t *obj, uint64_t * token, void ** ctx);
/** \brief 设置 加密（crypto） 哈希参数的请求输入参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param algo 输入算法编号
 * \param src 输入源数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param src_len 输入源数据长度（字节）
 */
void hs_common_virtio_crypto_hash_args_set_request(hs_common_virtio_crypto_hash_args_t *obj, uint32_t algo, const uint8_t * src, uint32_t src_len);
/** \brief 获取 加密（crypto） 哈希参数的请求输入参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param algo 输出算法编号；可为 NULL（为空时忽略）
 * \param src 输出源数据指针；可为 NULL（为空时忽略）
 * \param src_len 输出源数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_hash_args_get_request(const hs_common_virtio_crypto_hash_args_t *obj, uint32_t * algo, const uint8_t ** src, uint32_t * src_len);
/** \brief 设置 加密（crypto） 哈希参数的输出缓冲区参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param out 输入输出数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param out_cap 输入输出缓冲区容量（字节）
 * \param out_len 输入输出数据长度（字节）
 */
void hs_common_virtio_crypto_hash_args_set_output(hs_common_virtio_crypto_hash_args_t *obj, uint8_t * out, uint32_t out_cap, uint32_t out_len);
/** \brief 获取 加密（crypto） 哈希参数的输出缓冲区参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param out 输出输出数据指针；可为 NULL（为空时忽略）
 * \param out_cap 输出输出缓冲区容量（字节）；可为 NULL（为空时忽略）
 * \param out_len 输出输出数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_hash_args_get_output(const hs_common_virtio_crypto_hash_args_t *obj, uint8_t ** out, uint32_t * out_cap, uint32_t * out_len);
/** \brief 设置 加密（crypto） MAC 参数的算法参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param algo 输入算法编号
 */
void hs_common_virtio_crypto_mac_args_set_algorithm(hs_common_virtio_crypto_mac_args_t *obj, uint32_t algo);
/** \brief 获取 加密（crypto） MAC 参数的算法参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param algo 输出算法编号；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_mac_args_get_algorithm(const hs_common_virtio_crypto_mac_args_t *obj, uint32_t * algo);
/** \brief 设置 加密（crypto） MAC 参数的认证密钥字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param auth_key 输入认证密钥指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param auth_key_len 输入认证密钥长度（字节）
 */
void hs_common_virtio_crypto_mac_args_set_auth_key(hs_common_virtio_crypto_mac_args_t *obj, const uint8_t * auth_key, uint32_t auth_key_len);
/** \brief 获取 加密（crypto） MAC 参数的认证密钥字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param auth_key 输出认证密钥指针；可为 NULL（为空时忽略）
 * \param auth_key_len 输出认证密钥长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_mac_args_get_auth_key(const hs_common_virtio_crypto_mac_args_t *obj, const uint8_t ** auth_key, uint32_t * auth_key_len);
/** \brief 设置 加密（crypto） MAC 参数的输入数据字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param src 输入源数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param src_len 输入源数据长度（字节）
 */
void hs_common_virtio_crypto_mac_args_set_input(hs_common_virtio_crypto_mac_args_t *obj, const uint8_t * src, uint32_t src_len);
/** \brief 获取 加密（crypto） MAC 参数的输入数据字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param src 输出源数据指针；可为 NULL（为空时忽略）
 * \param src_len 输出源数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_mac_args_get_input(const hs_common_virtio_crypto_mac_args_t *obj, const uint8_t ** src, uint32_t * src_len);
/** \brief 设置 加密（crypto） MAC 参数的输出缓冲区参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param out 输入输出数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param out_cap 输入输出缓冲区容量（字节）
 * \param out_len 输入输出数据长度（字节）
 */
void hs_common_virtio_crypto_mac_args_set_output(hs_common_virtio_crypto_mac_args_t *obj, uint8_t * out, uint32_t out_cap, uint32_t out_len);
/** \brief 获取 加密（crypto） MAC 参数的输出缓冲区参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param out 输出输出数据指针；可为 NULL（为空时忽略）
 * \param out_cap 输出输出缓冲区容量（字节）；可为 NULL（为空时忽略）
 * \param out_len 输出输出数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_mac_args_get_output(const hs_common_virtio_crypto_mac_args_t *obj, uint8_t ** out, uint32_t * out_cap, uint32_t * out_len);
/** \brief 设置 加密（crypto） 对称加密参数的算法参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param algo 输入算法编号
 * \param op 输入操作类型
 * \param sym_op_type 输入对称操作类型
 * \param alg_chain_order 输入算法链顺序
 * \param hash_mode 输入哈希模式
 */
void hs_common_virtio_crypto_cipher_args_set_algorithm(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t algo, uint32_t op, uint32_t sym_op_type, uint32_t alg_chain_order, uint32_t hash_mode);
/** \brief 获取 加密（crypto） 对称加密参数的算法参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param algo 输出算法编号；可为 NULL（为空时忽略）
 * \param op 输出操作类型；可为 NULL（为空时忽略）
 * \param sym_op_type 输出对称操作类型；可为 NULL（为空时忽略）
 * \param alg_chain_order 输出算法链顺序；可为 NULL（为空时忽略）
 * \param hash_mode 输出哈希模式；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_algorithm(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * algo, uint32_t * op, uint32_t * sym_op_type, uint32_t * alg_chain_order, uint32_t * hash_mode);
/** \brief 设置 加密（crypto） 对称加密参数的哈希参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param hash_algo 输入哈希算法支持掩码
 * \param hash_result_len 输入哈希结果长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_hash(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t hash_algo, uint32_t hash_result_len);
/** \brief 获取 加密（crypto） 对称加密参数的哈希参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param hash_algo 输出哈希算法支持掩码；可为 NULL（为空时忽略）
 * \param hash_result_len 输出哈希结果长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_hash(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * hash_algo, uint32_t * hash_result_len);
/** \brief 设置 加密（crypto） 对称加密参数的加密密钥字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param cipher_key 输入对称加密密钥指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param cipher_key_len 输入对称密钥长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_cipher_key(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * cipher_key, uint32_t cipher_key_len);
/** \brief 获取 加密（crypto） 对称加密参数的加密密钥字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param cipher_key 输出对称加密密钥指针；可为 NULL（为空时忽略）
 * \param cipher_key_len 输出对称密钥长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_cipher_key(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** cipher_key, uint32_t * cipher_key_len);
/** \brief 设置 加密（crypto） 对称加密参数的认证密钥字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param auth_key 输入认证密钥指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param auth_key_len 输入认证密钥长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_auth_key(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * auth_key, uint32_t auth_key_len);
/** \brief 获取 加密（crypto） 对称加密参数的认证密钥字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param auth_key 输出认证密钥指针；可为 NULL（为空时忽略）
 * \param auth_key_len 输出认证密钥长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_auth_key(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** auth_key, uint32_t * auth_key_len);
/** \brief 设置 加密（crypto） 对称加密参数的初始向量（IV）字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param iv 输入初始向量（IV）指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param iv_len 输入初始向量长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_iv(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * iv, uint32_t iv_len);
/** \brief 获取 加密（crypto） 对称加密参数的初始向量（IV）字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param iv 输出初始向量（IV）指针；可为 NULL（为空时忽略）
 * \param iv_len 输出初始向量长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_iv(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** iv, uint32_t * iv_len);
/** \brief 设置 加密（crypto） 对称加密参数的源数据字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param src 输入源数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param src_len 输入源数据长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_src(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * src, uint32_t src_len);
/** \brief 获取 加密（crypto） 对称加密参数的源数据字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param src 输出源数据指针；可为 NULL（为空时忽略）
 * \param src_len 输出源数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_src(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** src, uint32_t * src_len);
/** \brief 设置 加密（crypto） 对称加密参数的附加认证数据（AAD）字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param aad 输入附加认证数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param aad_len 输入附加认证数据长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_aad(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * aad, uint32_t aad_len);
/** \brief 获取 加密（crypto） 对称加密参数的附加认证数据（AAD）字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param aad 输出附加认证数据指针；可为 NULL（为空时忽略）
 * \param aad_len 输出附加认证数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_aad(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** aad, uint32_t * aad_len);
/** \brief 设置 加密（crypto） 对称加密参数的偏移参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param cipher_start_src_offset 输入对称加密起始源偏移（字节）
 * \param len_to_cipher 输入待加密数据长度（字节）
 * \param hash_start_src_offset 输入哈希起始源偏移（字节）
 * \param len_to_hash 输入待哈希数据长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_offsets(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t cipher_start_src_offset, uint32_t len_to_cipher, uint32_t hash_start_src_offset, uint32_t len_to_hash);
/** \brief 获取 加密（crypto） 对称加密参数的偏移参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param cipher_start_src_offset 输出对称加密起始源偏移（字节）；可为 NULL（为空时忽略）
 * \param len_to_cipher 输出待加密数据长度（字节）；可为 NULL（为空时忽略）
 * \param hash_start_src_offset 输出哈希起始源偏移（字节）；可为 NULL（为空时忽略）
 * \param len_to_hash 输出待哈希数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_offsets(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * cipher_start_src_offset, uint32_t * len_to_cipher, uint32_t * hash_start_src_offset, uint32_t * len_to_hash);
/** \brief 设置 加密（crypto） 对称加密参数的输出缓冲区参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param dst 输入目的数据缓冲区指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param dst_cap 输入目的缓冲区容量（字节）
 * \param dst_len 输入目的数据长度（字节）
 * \param hash_out 输入哈希输出缓冲区指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param hash_cap 输入哈希输出缓冲区容量（字节）
 * \param hash_len 输入哈希输出长度（字节）
 */
void hs_common_virtio_crypto_cipher_args_set_output(hs_common_virtio_crypto_cipher_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len, uint8_t * hash_out, uint32_t hash_cap, uint32_t hash_len);
/** \brief 获取 加密（crypto） 对称加密参数的输出缓冲区参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param dst 输出目的数据缓冲区指针；可为 NULL（为空时忽略）
 * \param dst_cap 输出目的缓冲区容量（字节）；可为 NULL（为空时忽略）
 * \param dst_len 输出目的数据长度（字节）；可为 NULL（为空时忽略）
 * \param hash_out 输出哈希输出缓冲区指针；可为 NULL（为空时忽略）
 * \param hash_cap 输出哈希输出缓冲区容量（字节）；可为 NULL（为空时忽略）
 * \param hash_len 输出哈希输出长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_cipher_args_get_output(const hs_common_virtio_crypto_cipher_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len, uint8_t ** hash_out, uint32_t * hash_cap, uint32_t * hash_len);
/** \brief 设置 加密（crypto） AEAD 参数的算法参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param algo 输入算法编号
 * \param op 输入操作类型
 * \param tag_len 输入认证标签长度（字节）
 */
void hs_common_virtio_crypto_aead_args_set_algorithm(hs_common_virtio_crypto_aead_args_t *obj, uint32_t algo, uint32_t op, uint32_t tag_len);
/** \brief 获取 加密（crypto） AEAD 参数的算法参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param algo 输出算法编号；可为 NULL（为空时忽略）
 * \param op 输出操作类型；可为 NULL（为空时忽略）
 * \param tag_len 输出认证标签长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_aead_args_get_algorithm(const hs_common_virtio_crypto_aead_args_t *obj, uint32_t * algo, uint32_t * op, uint32_t * tag_len);
/** \brief 设置 加密（crypto） AEAD 参数的密钥字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param key 输入密钥数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param key_len 输入密钥长度（字节）
 */
void hs_common_virtio_crypto_aead_args_set_key(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * key, uint32_t key_len);
/** \brief 获取 加密（crypto） AEAD 参数的密钥字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param key 输出密钥数据指针；可为 NULL（为空时忽略）
 * \param key_len 输出密钥长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_aead_args_get_key(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** key, uint32_t * key_len);
/** \brief 设置 加密（crypto） AEAD 参数的初始向量（IV）字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param iv 输入初始向量（IV）指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param iv_len 输入初始向量长度（字节）
 */
void hs_common_virtio_crypto_aead_args_set_iv(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * iv, uint32_t iv_len);
/** \brief 获取 加密（crypto） AEAD 参数的初始向量（IV）字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param iv 输出初始向量（IV）指针；可为 NULL（为空时忽略）
 * \param iv_len 输出初始向量长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_aead_args_get_iv(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** iv, uint32_t * iv_len);
/** \brief 设置 加密（crypto） AEAD 参数的输入数据字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param src 输入源数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param src_len 输入源数据长度（字节）
 */
void hs_common_virtio_crypto_aead_args_set_input(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * src, uint32_t src_len);
/** \brief 获取 加密（crypto） AEAD 参数的输入数据字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param src 输出源数据指针；可为 NULL（为空时忽略）
 * \param src_len 输出源数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_aead_args_get_input(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** src, uint32_t * src_len);
/** \brief 设置 加密（crypto） AEAD 参数的附加认证数据（AAD）字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param aad 输入附加认证数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param aad_len 输入附加认证数据长度（字节）
 */
void hs_common_virtio_crypto_aead_args_set_aad(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * aad, uint32_t aad_len);
/** \brief 获取 加密（crypto） AEAD 参数的附加认证数据（AAD）字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param aad 输出附加认证数据指针；可为 NULL（为空时忽略）
 * \param aad_len 输出附加认证数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_aead_args_get_aad(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** aad, uint32_t * aad_len);
/** \brief 设置 加密（crypto） AEAD 参数的输出缓冲区参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param dst 输入目的数据缓冲区指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param dst_cap 输入目的缓冲区容量（字节）
 * \param dst_len 输入目的数据长度（字节）
 */
void hs_common_virtio_crypto_aead_args_set_output(hs_common_virtio_crypto_aead_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len);
/** \brief 获取 加密（crypto） AEAD 参数的输出缓冲区参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param dst 输出目的数据缓冲区指针；可为 NULL（为空时忽略）
 * \param dst_cap 输出目的缓冲区容量（字节）；可为 NULL（为空时忽略）
 * \param dst_len 输出目的数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_aead_args_get_output(const hs_common_virtio_crypto_aead_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len);
/** \brief 设置 加密（crypto） 非对称加密参数的算法参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param algo 输入算法编号
 * \param key_type 输入密钥类型
 * \param opcode 输入操作码
 */
void hs_common_virtio_crypto_akcipher_args_set_algorithm(hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t algo, uint32_t key_type, uint32_t opcode);
/** \brief 获取 加密（crypto） 非对称加密参数的算法参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param algo 输出算法编号；可为 NULL（为空时忽略）
 * \param key_type 输出密钥类型；可为 NULL（为空时忽略）
 * \param opcode 输出操作码；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_akcipher_args_get_algorithm(const hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t * algo, uint32_t * key_type, uint32_t * opcode);
/** \brief 设置 加密（crypto） 非对称加密参数的密钥字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param key 输入密钥数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param key_len 输入密钥长度（字节）
 */
void hs_common_virtio_crypto_akcipher_args_set_key(hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t * key, uint32_t key_len);
/** \brief 获取 加密（crypto） 非对称加密参数的密钥字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param key 输出密钥数据指针；可为 NULL（为空时忽略）
 * \param key_len 输出密钥长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_akcipher_args_get_key(const hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t ** key, uint32_t * key_len);
/** \brief 设置 加密（crypto） 非对称加密参数的参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param rsa_padding_algo 输入RSA 填充算法
 * \param rsa_hash_algo 输入RSA 哈希算法
 * \param ec_curve_id 输入椭圆曲线编号
 */
void hs_common_virtio_crypto_akcipher_args_set_params(hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t rsa_padding_algo, uint32_t rsa_hash_algo, uint32_t ec_curve_id);
/** \brief 获取 加密（crypto） 非对称加密参数的参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param rsa_padding_algo 输出RSA 填充算法；可为 NULL（为空时忽略）
 * \param rsa_hash_algo 输出RSA 哈希算法；可为 NULL（为空时忽略）
 * \param ec_curve_id 输出椭圆曲线编号；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_akcipher_args_get_params(const hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t * rsa_padding_algo, uint32_t * rsa_hash_algo, uint32_t * ec_curve_id);
/** \brief 设置 加密（crypto） 非对称加密参数的输入数据字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param src 输入源数据指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param src_len 输入源数据长度（字节）
 * \param verify_data_len 输入待验签数据长度（字节）
 */
void hs_common_virtio_crypto_akcipher_args_set_input(hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t * src, uint32_t src_len, uint32_t verify_data_len);
/** \brief 获取 加密（crypto） 非对称加密参数的输入数据字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param src 输出源数据指针；可为 NULL（为空时忽略）
 * \param src_len 输出源数据长度（字节）；可为 NULL（为空时忽略）
 * \param verify_data_len 输出待验签数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_akcipher_args_get_input(const hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t ** src, uint32_t * src_len, uint32_t * verify_data_len);
/** \brief 设置 加密（crypto） 非对称加密参数的输出缓冲区参数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param dst 输入目的数据缓冲区指针；可为 NULL（按函数约定表示无数据或零长度）
 * \param dst_cap 输入目的缓冲区容量（字节）
 * \param dst_len 输入目的数据长度（字节）
 */
void hs_common_virtio_crypto_akcipher_args_set_output(hs_common_virtio_crypto_akcipher_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len);
/** \brief 获取 加密（crypto） 非对称加密参数的输出缓冲区参数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param dst 输出目的数据缓冲区指针；可为 NULL（为空时忽略）
 * \param dst_cap 输出目的缓冲区容量（字节）；可为 NULL（为空时忽略）
 * \param dst_len 输出目的数据长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_akcipher_args_get_output(const hs_common_virtio_crypto_akcipher_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len);

/** \brief 设置 加密（crypto） 后端能力、队列与就绪状态回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param caps 输入能力配置结构体指针；可为 NULL（按函数约定清零或不设置）
 * \param queue_size 输入队列大小
 * \param get_caps 输入后端回调函数指针（获取后端能力）；可为 NULL（表示未提供该回调）
 * \param is_ready 输入后端回调函数指针（查询硬件就绪状态）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_caps_ready(
        hs_common_virtio_crypto_backend_t *backend,
        const hs_common_virtio_crypto_caps_t *caps, uint32_t queue_size,
        int (*get_caps)(hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_caps_t *caps),
        int (*is_ready)(hs_common_virtio_crypto_t *dev, uint32_t *ready));
/** \brief 获取 加密（crypto） 后端能力、队列与就绪状态回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param caps 输出能力配置结构体指针；可为 NULL（为空时忽略）
 * \param queue_size 输出队列大小；可为 NULL（为空时忽略）
 * \param get_caps 输出后端回调函数指针（获取后端能力）；可为 NULL（为空时忽略）
 * \param is_ready 输出后端回调函数指针（查询硬件就绪状态）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_caps_ready(
        const hs_common_virtio_crypto_backend_t *backend,
        hs_common_virtio_crypto_caps_t *caps, uint32_t *queue_size,
        int (**get_caps)(hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_caps_t *caps),
        int (**is_ready)(hs_common_virtio_crypto_t *dev, uint32_t *ready));
/** \brief 设置 加密（crypto） 后端会话创建/销毁回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param session_create 输入后端回调函数指针（创建加密会话）；可为 NULL（表示未提供该回调）
 * \param session_destroy 输入后端回调函数指针（销毁加密会话）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_session_callbacks(
        hs_common_virtio_crypto_backend_t *backend,
        int (*session_create)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, const hs_common_virtio_crypto_session_params_t *p, const uint8_t *key, uint32_t key_len, const uint8_t *auth_key, uint32_t auth_key_len, uintptr_t *handle),
        int (*session_destroy)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, uintptr_t handle));
/** \brief 获取 加密（crypto） 后端会话创建/销毁回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param session_create 输出后端回调函数指针（创建加密会话）；可为 NULL（为空时忽略）
 * \param session_destroy 输出后端回调函数指针（销毁加密会话）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_session_callbacks(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**session_create)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, const hs_common_virtio_crypto_session_params_t *p, const uint8_t *key, uint32_t key_len, const uint8_t *auth_key, uint32_t auth_key_len, uintptr_t *handle),
        int (**session_destroy)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, uintptr_t handle));
/** \brief 设置 加密（crypto） 后端哈希算法回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param hash 输入后端回调函数指针（执行哈希计算）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_hash_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*hash)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_hash_args_t *args));
/** \brief 获取 加密（crypto） 后端哈希算法回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param hash 输出后端回调函数指针（执行哈希计算）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_hash_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**hash)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_hash_args_t *args));
/** \brief 设置 加密（crypto） 后端MAC 算法回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param mac 输入后端回调函数指针（执行 MAC 计算）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_mac_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*mac)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_mac_args_t *args));
/** \brief 获取 加密（crypto） 后端MAC 算法回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param mac 输出后端回调函数指针（执行 MAC 计算）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_mac_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**mac)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_mac_args_t *args));
/** \brief 设置 加密（crypto） 后端对称加密回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cipher 输入后端回调函数指针（执行对称加密/解密）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_cipher_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*cipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_cipher_args_t *args));
/** \brief 获取 加密（crypto） 后端对称加密回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cipher 输出后端回调函数指针（执行对称加密/解密）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_cipher_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**cipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_cipher_args_t *args));
/** \brief 设置 加密（crypto） 后端AEAD 算法回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param aead 输入后端回调函数指针（执行 AEAD 加密/解密）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_aead_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*aead)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_aead_args_t *args));
/** \brief 获取 加密（crypto） 后端AEAD 算法回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param aead 输出后端回调函数指针（执行 AEAD 加密/解密）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_aead_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**aead)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_aead_args_t *args));
/** \brief 设置 加密（crypto） 后端非对称加密回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param akcipher 输入后端回调函数指针（执行非对称运算）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_akcipher_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*akcipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_akcipher_args_t *args));
/** \brief 获取 加密（crypto） 后端非对称加密回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param akcipher 输出后端回调函数指针（执行非对称运算）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_akcipher_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**akcipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_akcipher_args_t *args));
/** \brief 设置 加密（crypto） 后端IPsec 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param ipsec 输入后端回调函数指针（执行 IPsec 运算）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_ipsec_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*ipsec)(hs_common_virtio_crypto_t *dev, uintptr_t session_or_resource, const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, uint32_t *dst_len));
/** \brief 获取 加密（crypto） 后端IPsec 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param ipsec 输出后端回调函数指针（执行 IPsec 运算）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_ipsec_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**ipsec)(hs_common_virtio_crypto_t *dev, uintptr_t session_or_resource, const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, uint32_t *dst_len));
/** \brief 设置 加密（crypto） 后端完成轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param poll_completions 输入后端回调函数指针（轮询完成事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_completion_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_crypto_t *dev, void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_crypto_t *poll_ctx, uint32_t max));
/** \brief 获取 加密（crypto） 后端完成轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param poll_completions 输出后端回调函数指针（轮询完成事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_completion_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_crypto_t *dev, void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_crypto_t *poll_ctx, uint32_t max));
/** \brief 设置 加密（crypto） 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cancel 输入后端回调函数指针（取消异步请求）；可为 NULL（表示未提供该回调）
 * \param reset 输入后端回调函数指针（复位后端）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_crypto_backend_set_lifecycle_callbacks(
        hs_common_virtio_crypto_backend_t *backend,
        void (*cancel)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_crypto_t *dev));
/** \brief 获取 加密（crypto） 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cancel 输出后端回调函数指针（取消异步请求）；可为 NULL（为空时忽略）
 * \param reset 输出后端回调函数指针（复位后端）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_crypto_backend_get_lifecycle_callbacks(
        const hs_common_virtio_crypto_backend_t *backend,
        void (**cancel)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_crypto_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_CRYPTO_H__
