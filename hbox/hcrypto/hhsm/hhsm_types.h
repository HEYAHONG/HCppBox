/***************************************************************
 * Name:      hhsm_types.h
 * Purpose:   声明HBox HSM基础类型
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_TYPES_H__
#define __HHSM_TYPES_H__
#include "../../hdefaults.h"
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

/*
 * 公共ABI版本。结构以struct_size进行版本化，只允许在末尾追加字段；
 * provider接口表以abi_version/struct_size校验，旧运行时仅读取已声明前缀。
 */
#define HHSM_ABI_VERSION                        (1U)
#define HHSM_PROVIDER_ABI_VERSION               HHSM_ABI_VERSION

/*
 * 固定容量配置（可通过HBOX_CONFIG_HEADER或编译选项覆盖）。
 */
#ifndef HHSM_PROVIDER_NAME_MAX
#define HHSM_PROVIDER_NAME_MAX                  (64U)
#endif
#ifndef HHSM_MANUFACTURER_MAX
#define HHSM_MANUFACTURER_MAX                   (32U)
#endif
#ifndef HHSM_MODEL_MAX
#define HHSM_MODEL_MAX                          (32U)
#endif
#ifndef HHSM_VERSION_MAX
#define HHSM_VERSION_MAX                        (16U)
#endif
#ifndef HHSM_LABEL_MAX
#define HHSM_LABEL_MAX                          (64U)
#endif
#ifndef HHSM_DESCRIPTION_MAX
#define HHSM_DESCRIPTION_MAX                    (64U)
#endif
#ifndef HHSM_SOFT_MAX_SLOTS
#define HHSM_SOFT_MAX_SLOTS                     (4U)
#endif
#ifndef HHSM_SOFT_MAX_SESSIONS
#define HHSM_SOFT_MAX_SESSIONS                  (32U)
#endif
#ifndef HHSM_SOFT_PIN_MIN_LENGTH
#define HHSM_SOFT_PIN_MIN_LENGTH                (4U)
#endif
#ifndef HHSM_SOFT_PIN_MAX_LENGTH
#define HHSM_SOFT_PIN_MAX_LENGTH                (64U)
#endif
#ifndef HHSM_SOFT_PIN_MAX_TRIES
#define HHSM_SOFT_PIN_MAX_TRIES                 (5U)
#endif
#ifndef HHSM_SOFT_PIN_LOCKOUT_MS
#define HHSM_SOFT_PIN_LOCKOUT_MS                (60000U)
#endif
#ifndef HHSM_SOFT_PIN_FAILURE_DELAY_MS
#define HHSM_SOFT_PIN_FAILURE_DELAY_MS          (0U)
#endif
#ifndef HHSM_SOFT_SESSION_TIMEOUT_MS
#define HHSM_SOFT_SESSION_TIMEOUT_MS            (300000U)
#endif
#ifndef HHSM_SOFT_PIN_HASH_ITERATIONS
#define HHSM_SOFT_PIN_HASH_ITERATIONS           (10000U)
#endif
#ifndef HHSM_SOFT_PIN_HASH_ITERATIONS_MAX
#define HHSM_SOFT_PIN_HASH_ITERATIONS_MAX       (10000000U)
#endif
#ifndef HHSM_SOFT_PIN_SALT_LENGTH
#define HHSM_SOFT_PIN_SALT_LENGTH               (16U)
#endif
#ifndef HHSM_SOFT_PIN_HASH_LENGTH
#define HHSM_SOFT_PIN_HASH_LENGTH               (32U)
#endif
#ifndef HHSM_OBJECT_LABEL_MAX
#define HHSM_OBJECT_LABEL_MAX                   (64U)
#endif
#ifndef HHSM_OBJECT_ID_MAX
#define HHSM_OBJECT_ID_MAX                      (32U)
#endif
#ifndef HHSM_OBJECT_MAX_MECHANISMS
#define HHSM_OBJECT_MAX_MECHANISMS              (8U)
#endif
#ifndef HHSM_SOFT_MAX_OBJECTS
#define HHSM_SOFT_MAX_OBJECTS                   (32U)
#endif
#ifndef HHSM_SOFT_MAX_OBJECT_BYTES
#define HHSM_SOFT_MAX_OBJECT_BYTES              (65536U)
#endif
#ifndef HHSM_SOFT_MAX_MECHANISM_OPERATIONS
#define HHSM_SOFT_MAX_MECHANISM_OPERATIONS      (16U)
#endif
#ifndef HHSM_MOCK_MAX_MECHANISM_OPERATIONS
#define HHSM_MOCK_MAX_MECHANISM_OPERATIONS      (16U)
#endif
#ifndef HHSM_SOFT_MAX_HPKE_CONTEXTS
#define HHSM_SOFT_MAX_HPKE_CONTEXTS             (8U)
#endif
#ifndef HHSM_MOCK_MAX_HPKE_CONTEXTS
#define HHSM_MOCK_MAX_HPKE_CONTEXTS             (8U)
#endif
#ifndef HHSM_MAX_DH_PARAM_BYTES
#define HHSM_MAX_DH_PARAM_BYTES                 (1024U)
#endif
#ifndef HHSM_MECHANISM_MAX_INPUT_LENGTH
#define HHSM_MECHANISM_MAX_INPUT_LENGTH         (1024U*1024U)
#endif
#ifndef HHSM_MECHANISM_MAX_OUTPUT_LENGTH
#define HHSM_MECHANISM_MAX_OUTPUT_LENGTH        (1024U*1024U)
#endif
#ifndef HHSM_MECHANISM_MAX_AAD_LENGTH
#define HHSM_MECHANISM_MAX_AAD_LENGTH           (1024U*1024U)
#endif
#ifndef HHSM_SOFT_MAX_STATES
#define HHSM_SOFT_MAX_STATES                    (16U)
#endif
#ifndef HHSM_SOFT_MAX_STATE_BYTES
#define HHSM_SOFT_MAX_STATE_BYTES               (65536U)
#endif
#ifndef HHSM_SOFT_PERSIST_PASSPHRASE_MAX
#define HHSM_SOFT_PERSIST_PASSPHRASE_MAX        (128U)
#endif
#ifndef HHSM_SOFT_PERSIST_SALT_LENGTH
#define HHSM_SOFT_PERSIST_SALT_LENGTH           (16U)
#endif
#ifndef HHSM_SOFT_PERSIST_NONCE_LENGTH
#define HHSM_SOFT_PERSIST_NONCE_LENGTH          (12U)
#endif
#ifndef HHSM_SOFT_PERSIST_TAG_LENGTH
#define HHSM_SOFT_PERSIST_TAG_LENGTH            (16U)
#endif
#ifndef HHSM_SOFT_PERSIST_KDF_ITERATIONS
#define HHSM_SOFT_PERSIST_KDF_ITERATIONS        (10000U)
#endif
#ifndef HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX
#define HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX    (10000000U)
#endif
#ifndef HHSM_PERSIST_MAX_PLAINTEXT_BYTES
#define HHSM_PERSIST_MAX_PLAINTEXT_BYTES        (4U*1024U*1024U)
#endif
#ifndef HHSM_STORAGE_KEY_MAX
#define HHSM_STORAGE_KEY_MAX                    (64U)
#endif
#ifndef HHSM_MOCK_MAX_OBJECTS
#define HHSM_MOCK_MAX_OBJECTS                   (16U)
#endif
#ifndef HHSM_MEMORY_STORE_MAX_ENTRIES
#define HHSM_MEMORY_STORE_MAX_ENTRIES           (16U)
#endif
#ifndef HHSM_MEMORY_STORE_MAX_VALUE_BYTES
#define HHSM_MEMORY_STORE_MAX_VALUE_BYTES       (1048576U)
#endif
#ifndef HHSM_MEMORY_STORE_MAX_KEY_LENGTH
#define HHSM_MEMORY_STORE_MAX_KEY_LENGTH        (HHSM_STORAGE_KEY_MAX)
#endif
#ifndef HHSM_MOCK_MAX_SLOTS
#define HHSM_MOCK_MAX_SLOTS                     (8U)
#endif
#ifndef HHSM_MOCK_MAX_SESSIONS
#define HHSM_MOCK_MAX_SESSIONS                  (16U)
#endif
#ifndef HHSM_MOCK_MAX_OPERATIONS
#define HHSM_MOCK_MAX_OPERATIONS                (8U)
#endif
#ifndef HHSM_PKCS11_ENABLE
#define HHSM_PKCS11_ENABLE                      (0)
#endif
#ifndef HHSM_PKCS11_MAX_SLOTS
#define HHSM_PKCS11_MAX_SLOTS                   (16U)
#endif
#ifndef HHSM_PKCS11_MAX_SESSIONS
#define HHSM_PKCS11_MAX_SESSIONS                (32U)
#endif
#ifndef HHSM_PKCS11_MAX_OBJECTS
#define HHSM_PKCS11_MAX_OBJECTS                 (128U)
#endif
#ifndef HHSM_PKCS11_MAX_MECHANISM_OPERATIONS
#define HHSM_PKCS11_MAX_MECHANISM_OPERATIONS    (16U)
#endif
#ifndef HHSM_PKCS11_MAX_MECHANISM_MAPS
#define HHSM_PKCS11_MAX_MECHANISM_MAPS          (8U)
#endif

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef uint64_t hhsm_slot_id_t;
typedef uint64_t hhsm_token_id_t;
typedef uint64_t hhsm_session_id_t;
typedef uint64_t hhsm_object_id_t;

/* 不透明句柄，扩展字段仅通过运行时分配与访问。 */
typedef struct hhsm_context hhsm_context_t;
typedef struct hhsm_provider hhsm_provider_t;
typedef struct hhsm_session hhsm_session_t;
typedef struct hhsm_operation hhsm_operation_t;
typedef struct hhsm_object hhsm_object_t;
typedef struct hhsm_atomic_state hhsm_atomic_state_t;
typedef struct hhsm_mechanism_operation hhsm_mechanism_operation_t;
typedef struct hhsm_mechanism_params hhsm_mechanism_params_t;
typedef struct hhsm_hpke_context hhsm_hpke_context_t;
typedef struct hhsm_stateful_signature_info hhsm_stateful_signature_info_t;

/* 统一错误码。所有失败路径均为失败关闭，未知错误值按失败处理。 */
typedef enum hhsm_error
{
    HHSM_OK = 0,
    HHSM_ERR_INVALID_ARGUMENT = 1,
    HHSM_ERR_NOT_INITIALIZED = 2,
    HHSM_ERR_NOT_SUPPORTED = 3,
    HHSM_ERR_NOT_FOUND = 4,
    HHSM_ERR_ALREADY_EXISTS = 5,
    HHSM_ERR_NO_MEMORY = 6,
    HHSM_ERR_BUFFER_TOO_SMALL = 7,
    HHSM_ERR_BUSY = 8,
    HHSM_ERR_PROVIDER_FAILURE = 9,
    HHSM_ERR_INVALID_HANDLE = 10,
    HHSM_ERR_INVALID_STATE = 11,
    HHSM_ERR_SLOT_NOT_FOUND = 12,
    HHSM_ERR_TOKEN_NOT_PRESENT = 13,
    HHSM_ERR_TOKEN_NOT_INITIALIZED = 14,
    HHSM_ERR_TOKEN_ALREADY_INITIALIZED = 15,
    HHSM_ERR_TOKEN_REMOVED = 16,
    HHSM_ERR_TOKEN_LOCKED = 17,
    HHSM_ERR_SESSION_CLOSED = 18,
    HHSM_ERR_SESSION_EXPIRED = 19,
    HHSM_ERR_SESSION_LIMIT = 20,
    HHSM_ERR_NOT_LOGGED_IN = 21,
    HHSM_ERR_ALREADY_LOGGED_IN = 22,
    HHSM_ERR_ROLE_INVALID = 23,
    HHSM_ERR_ACCESS_DENIED = 24,
    HHSM_ERR_READ_ONLY = 25,
    HHSM_ERR_PIN_INVALID = 26,
    HHSM_ERR_PIN_TOO_SHORT = 27,
    HHSM_ERR_PIN_TOO_LONG = 28,
    HHSM_ERR_PIN_INCORRECT = 29,
    HHSM_ERR_PIN_LOCKED = 30,
    HHSM_ERR_PIN_DELAY = 31,
    HHSM_ERR_PIN_NOT_INITIALIZED = 32,
    HHSM_ERR_OPERATION_PENDING = 33,
    HHSM_ERR_OPERATION_CANCELLED = 34,
    HHSM_ERR_OPERATION_TIMEOUT = 35,
    HHSM_ERR_POLICY = 36,
    HHSM_ERR_INTERNAL = 37,
    HHSM_ERR_INTEGRITY = 38,
    HHSM_ERR_AUTHENTICATION = 39,
    HHSM_ERR_VERSION = 40,
    HHSM_ERR_ROLLBACK = 41,
    HHSM_ERR_CONFLICT = 42,
    HHSM_ERR_STORAGE = 43
} hhsm_error_t;

/* 会话角色：未登录/访客、普通用户、安全官(SO)。 */
typedef enum hhsm_role
{
    HHSM_ROLE_PUBLIC = 0,
    HHSM_ROLE_USER = 1,
    HHSM_ROLE_SO = 2
} hhsm_role_t;

/* 能力位。未声明能力必须明确返回HHSM_ERR_NOT_SUPPORTED。 */
#define HHSM_CAP_NONE                   (UINT64_C(0))
#define HHSM_CAP_TOKEN_INIT             (UINT64_C(1) << 0)
#define HHSM_CAP_TOKEN_UNINIT           (UINT64_C(1) << 1)
#define HHSM_CAP_FACTORY_RESET          (UINT64_C(1) << 2)
#define HHSM_CAP_SO_PIN                 (UINT64_C(1) << 3)
#define HHSM_CAP_USER_PIN               (UINT64_C(1) << 4)
#define HHSM_CAP_USER_PIN_UNBLOCK       (UINT64_C(1) << 5)
#define HHSM_CAP_SESSION_RO             (UINT64_C(1) << 6)
#define HHSM_CAP_SESSION_RW             (UINT64_C(1) << 7)
#define HHSM_CAP_PIN_LOCKOUT            (UINT64_C(1) << 8)
#define HHSM_CAP_AUDIT                  (UINT64_C(1) << 9)
#define HHSM_CAP_ASYNC                  (UINT64_C(1) << 10)
#define HHSM_CAP_BACKUP                 (UINT64_C(1) << 11)
#define HHSM_CAP_OBJECT_STORE           (UINT64_C(1) << 16)
#define HHSM_CAP_SYMMETRIC              (UINT64_C(1) << 17)
#define HHSM_CAP_ASYMMETRIC             (UINT64_C(1) << 18)
#define HHSM_CAP_KEY_AGREEMENT          (UINT64_C(1) << 19)
#define HHSM_CAP_POST_QUANTUM           (UINT64_C(1) << 20)
#define HHSM_CAP_STATEFUL_SIGNATURE     (UINT64_C(1) << 21)
#define HHSM_CAP_RANDOM                 (UINT64_C(1) << 22)
#define HHSM_CAP_KEM                    (UINT64_C(1) << 23)
#define HHSM_CAP_HPKE                   (UINT64_C(1) << 24)

/*
 * 机制标识。按算法族分组，已发布值保持不变。
 * 对称/AEAD/摘要/MAC/KDF/RNG、传统非对称、密钥协商/KEM/HPKE均已实现；
 * 后量子/有状态签名标识保留给后续批次，软件与mock后端在未实现时不会声明支持。
 */
typedef enum hhsm_mechanism
{
    HHSM_MECH_NONE = 0,

    /* 对称/AEAD分组与流密码 0x0100-0x01FF */
    HHSM_MECH_AES_CBC = 0x0101,
    HHSM_MECH_AES_GCM = 0x0102,
    HHSM_MECH_AES_KEY_WRAP = 0x0103,
    HHSM_MECH_CHACHA20_POLY1305 = 0x0104,
    HHSM_MECH_AES_ECB = 0x0105,
    HHSM_MECH_AES_CTR = 0x0106,
    HHSM_MECH_AES_CFB = 0x0107,
    HHSM_MECH_AES_OFB = 0x0108,
    HHSM_MECH_AES_CCM = 0x0109,
    HHSM_MECH_AES_OCB = 0x010A,
    HHSM_MECH_AES_SIV = 0x010B,
    HHSM_MECH_AES_GCM_SIV = 0x010C,
    HHSM_MECH_AES_EAX = 0x010D,
    HHSM_MECH_AES_XTS = 0x010E,
    HHSM_MECH_AES_CTS = 0x010F,
    HHSM_MECH_AES_KEY_WRAP_PAD = 0x0110,
    HHSM_MECH_DES3_KEY_WRAP = 0x0111,

    HHSM_MECH_ARIA_ECB = 0x0120,
    HHSM_MECH_ARIA_CBC = 0x0121,
    HHSM_MECH_ARIA_CTR = 0x0122,
    HHSM_MECH_ARIA_CFB = 0x0123,
    HHSM_MECH_ARIA_OFB = 0x0124,
    HHSM_MECH_ARIA_GCM = 0x0125,
    HHSM_MECH_ARIA_CCM = 0x0126,

    HHSM_MECH_CAMELLIA_ECB = 0x0130,
    HHSM_MECH_CAMELLIA_CBC = 0x0131,
    HHSM_MECH_CAMELLIA_CTR = 0x0132,
    HHSM_MECH_CAMELLIA_CFB = 0x0133,
    HHSM_MECH_CAMELLIA_OFB = 0x0134,
    HHSM_MECH_CAMELLIA_GCM = 0x0135,

    HHSM_MECH_SM4_ECB = 0x0140,
    HHSM_MECH_SM4_CBC = 0x0141,
    HHSM_MECH_SM4_CTR = 0x0142,
    HHSM_MECH_SM4_CFB = 0x0143,
    HHSM_MECH_SM4_OFB = 0x0144,
    HHSM_MECH_SM4_GCM = 0x0145,
    HHSM_MECH_SM4_CCM = 0x0146,
    HHSM_MECH_SM4_XTS = 0x0147,

    HHSM_MECH_DES_ECB = 0x0150,
    HHSM_MECH_DES_CBC = 0x0151,
    HHSM_MECH_DES3_ECB = 0x0152,
    HHSM_MECH_DES3_CBC = 0x0153,
    HHSM_MECH_DESX_ECB = 0x0154,
    HHSM_MECH_DESX_CBC = 0x0155,

    HHSM_MECH_BLOWFISH_ECB = 0x0160,
    HHSM_MECH_BLOWFISH_CBC = 0x0161,
    HHSM_MECH_CAST5_ECB = 0x0162,
    HHSM_MECH_CAST5_CBC = 0x0163,
    HHSM_MECH_IDEA_ECB = 0x0164,
    HHSM_MECH_IDEA_CBC = 0x0165,
    HHSM_MECH_RC2_ECB = 0x0166,
    HHSM_MECH_RC2_CBC = 0x0167,
    HHSM_MECH_RC2_CTR = 0x0168,
    HHSM_MECH_RC2_CFB = 0x0169,
    HHSM_MECH_RC2_OFB = 0x016A,
    HHSM_MECH_RC5_ECB = 0x016B,
    HHSM_MECH_RC5_CBC = 0x016C,
    HHSM_MECH_SEED_ECB = 0x016D,
    HHSM_MECH_SEED_CBC = 0x016E,
    HHSM_MECH_SERPENT_ECB = 0x016F,
    HHSM_MECH_SERPENT_CBC = 0x0170,
    HHSM_MECH_SERPENT_CTR = 0x0171,
    HHSM_MECH_SERPENT_CFB = 0x0172,
    HHSM_MECH_SERPENT_OFB = 0x0173,
    HHSM_MECH_TWOFISH_ECB = 0x0174,
    HHSM_MECH_TWOFISH_CBC = 0x0175,
    HHSM_MECH_TWOFISH_CTR = 0x0176,
    HHSM_MECH_TWOFISH_CFB = 0x0177,
    HHSM_MECH_TWOFISH_OFB = 0x0178,

    HHSM_MECH_CHACHA20 = 0x0180,
    HHSM_MECH_SALSA20 = 0x0181,
    HHSM_MECH_RC4 = 0x0182,
    HHSM_MECH_RC4_HMAC_MD5 = 0x0183,
    HHSM_MECH_NULL_CIPHER = 0x0184,
    HHSM_MECH_ASCON_AEAD128 = 0x0185,

    HHSM_MECH_MAGMA_ECB = 0x0190,
    HHSM_MECH_KUZNYECHIK_ECB = 0x0191,
    HHSM_MECH_GOST28147_ECB = 0x0192,
    HHSM_MECH_MAGMA_CTR = 0x0193,
    HHSM_MECH_KUZNYECHIK_CTR = 0x0194,
    HHSM_MECH_MAGMA_MGM = 0x0195,
    HHSM_MECH_KUZNYECHIK_MGM = 0x0196,
    HHSM_MECH_GOST28147_CNT = 0x0197,

    /* 摘要/XOF 0x0200-0x02FF */
    HHSM_MECH_SHA256 = 0x0201,
    HHSM_MECH_SHA384 = 0x0202,
    HHSM_MECH_SHA512 = 0x0203,
    HHSM_MECH_SHA3_256 = 0x0204,
    HHSM_MECH_SHA3_224 = 0x0205,
    HHSM_MECH_SHA3_384 = 0x0206,
    HHSM_MECH_SHA3_512 = 0x0207,
    HHSM_MECH_SHA3_SHAKE128 = 0x0208,
    HHSM_MECH_SHA3_SHAKE256 = 0x0209,
    HHSM_MECH_SHA1 = 0x020A,
    HHSM_MECH_SHA224 = 0x020B,
    HHSM_MECH_SHA512_224 = 0x020C,
    HHSM_MECH_SHA512_256 = 0x020D,
    HHSM_MECH_MD4 = 0x020E,
    HHSM_MECH_MD5 = 0x020F,
    HHSM_MECH_MD2 = 0x0210,
    HHSM_MECH_MDC2 = 0x0211,
    HHSM_MECH_WHIRLPOOL = 0x0212,
    HHSM_MECH_BLAKE2B = 0x0213,
    HHSM_MECH_BLAKE2S = 0x0214,
    HHSM_MECH_CSHAKE128 = 0x0215,
    HHSM_MECH_CSHAKE256 = 0x0216,
    HHSM_MECH_TURBOSHAKE128 = 0x0217,
    HHSM_MECH_TURBOSHAKE256 = 0x0218,
    HHSM_MECH_KT128 = 0x0219,
    HHSM_MECH_KT256 = 0x021A,
    HHSM_MECH_RIPEMD160 = 0x021B,
    HHSM_MECH_SM3 = 0x021C,
    HHSM_MECH_NULL_DIGEST = 0x021D,
    HHSM_MECH_ASCON_HASH256 = 0x021E,
    HHSM_MECH_STREEBOG256 = 0x021F,
    HHSM_MECH_STREEBOG512 = 0x0220,

    /* MAC 0x0300-0x03FF */
    HHSM_MECH_HMAC_SHA256 = 0x0301,
    HHSM_MECH_HMAC_SHA1 = 0x0302,
    HHSM_MECH_HMAC_SHA224 = 0x0303,
    HHSM_MECH_HMAC_SHA384 = 0x0304,
    HHSM_MECH_HMAC_SHA512 = 0x0305,
    HHSM_MECH_HMAC_SHA3_224 = 0x0306,
    HHSM_MECH_HMAC_SHA3_256 = 0x0307,
    HHSM_MECH_HMAC_SHA3_384 = 0x0308,
    HHSM_MECH_HMAC_SHA3_512 = 0x0309,
    HHSM_MECH_HMAC_SM3 = 0x030A,
    HHSM_MECH_HMAC_RIPEMD160 = 0x030B,
    HHSM_MECH_HMAC_MD5 = 0x030C,
    HHSM_MECH_HMAC_MD4 = 0x030D,
    HHSM_MECH_HMAC_STREEBOG256 = 0x030E,
    HHSM_MECH_HMAC_STREEBOG512 = 0x030F,
    HHSM_MECH_CMAC_AES = 0x0310,
    HHSM_MECH_CMAC_DES3 = 0x0311,
    HHSM_MECH_GMAC_AES = 0x0312,
    HHSM_MECH_KMAC128 = 0x0313,
    HHSM_MECH_KMAC256 = 0x0314,
    HHSM_MECH_POLY1305 = 0x0315,
    HHSM_MECH_UMAC = 0x0316,
    HHSM_MECH_SIPHASH = 0x0317,
    HHSM_MECH_SIPHASH13 = 0x0318,
    HHSM_MECH_OMAC_GOST = 0x0319,
    HHSM_MECH_IMIT_GOST28147 = 0x031A,

    /* KDF 0x0400-0x04FF */
    HHSM_MECH_HKDF = 0x0401,
    HHSM_MECH_PBKDF2 = 0x0402,
    HHSM_MECH_PBKDF1 = 0x0403,
    HHSM_MECH_SCRYPT = 0x0404,
    HHSM_MECH_ARGON2_D = 0x0405,
    HHSM_MECH_ARGON2_I = 0x0406,
    HHSM_MECH_ARGON2_ID = 0x0407,
    HHSM_MECH_SSHKDF = 0x0408,
    HHSM_MECH_IKEV2KDF = 0x0409,
    HHSM_MECH_KRB5KDF = 0x040A,
    HHSM_MECH_SNMPKDF = 0x040B,
    HHSM_MECH_SRTPKDF = 0x040C,
    HHSM_MECH_PVKKDF = 0x040D,
    HHSM_MECH_HMACDRBG_KDF = 0x040E,
    HHSM_MECH_KBKDF = 0x040F,
    HHSM_MECH_SSKDF = 0x0410,
    HHSM_MECH_X963KDF = 0x0411,
    HHSM_MECH_X942KDF = 0x0412,
    HHSM_MECH_TLS_PRF = 0x0413,

    /* 传统非对称签名/加解密 0x0500-0x06FF */
    HHSM_MECH_RSA_PKCS1_V15 = 0x0501,
    HHSM_MECH_RSA_PSS = 0x0502,
    HHSM_MECH_RSA_OAEP = 0x0503,
    HHSM_MECH_RSA_RSASVE = 0x0504,
    HHSM_MECH_ECDSA = 0x0601,
    HHSM_MECH_ECDH = 0x0602,
    HHSM_MECH_EDDSA = 0x0603,
    HHSM_MECH_SM2 = 0x0604,
    HHSM_MECH_DH = 0x0605,
    HHSM_MECH_DSA = 0x0606,
    HHSM_MECH_GOST_R3410_2012 = 0x0607,
    HHSM_MECH_X25519 = 0x0608,
    HHSM_MECH_X448 = 0x0609,
    HHSM_MECH_SM2_ECDH = 0x060A,
    HHSM_MECH_GOST_VKO = 0x060B,

    /* KEM/HPKE与后量子/有状态签名 */
    HHSM_MECH_KEM = 0x0701,
    HHSM_MECH_ML_KEM = 0x0702,
    HHSM_MECH_HPKE = 0x0703,
    HHSM_MECH_FRODO_KEM = 0x0704,
    HHSM_MECH_SNTRUP_KEM = 0x0705,
    HHSM_MECH_HYBRID_KEM = 0x0706,
    HHSM_MECH_ML_DSA = 0x0801,
    HHSM_MECH_SLH_DSA = 0x0802,
    HHSM_MECH_LMS = 0x0803,
    HHSM_MECH_XMSS = 0x0804,
    HHSM_MECH_FALCON = 0x0805,
    HHSM_MECH_HSS = 0x0806,

    /* RNG/DRBG 0x0900-0x09FF */
    HHSM_MECH_RANDOM = 0x0901,
    HHSM_MECH_DRBG_CTR = 0x0902,
    HHSM_MECH_DRBG_HASH = 0x0903,
    HHSM_MECH_DRBG_HMAC = 0x0904
} hhsm_mechanism_t;

/* 对象类，预留后续密钥/证书对象模型扩展。 */
typedef enum hhsm_object_class
{
    HHSM_OBJECT_CLASS_NONE = 0,
    HHSM_OBJECT_CLASS_DATA = 1,
    HHSM_OBJECT_CLASS_CERTIFICATE = 2,
    HHSM_OBJECT_CLASS_PUBLIC_KEY = 3,
    HHSM_OBJECT_CLASS_PRIVATE_KEY = 4,
    HHSM_OBJECT_CLASS_SECRET_KEY = 5,
    HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS = 6
} hhsm_object_class_t;

/* 权限位，按会话角色和读写标志检查。 */
typedef uint32_t hhsm_permission_t;
#define HHSM_PERM_NONE                  (0U)
#define HHSM_PERM_TOKEN_INFO            (1U << 0)
#define HHSM_PERM_SESSION_OPEN          (1U << 1)
#define HHSM_PERM_TOKEN_INIT            (1U << 2)
#define HHSM_PERM_TOKEN_UNINIT          (1U << 3)
#define HHSM_PERM_SO_PIN_CHANGE         (1U << 4)
#define HHSM_PERM_USER_PIN_SET          (1U << 5)
#define HHSM_PERM_USER_PIN_CHANGE       (1U << 6)
#define HHSM_PERM_USER_PIN_UNBLOCK      (1U << 7)
#define HHSM_PERM_SO_LOGIN              (1U << 8)
#define HHSM_PERM_USER_LOGIN            (1U << 9)
#define HHSM_PERM_FACTORY_RESET         (1U << 10)
#define HHSM_PERM_OBJECT_READ           (1U << 11)
#define HHSM_PERM_OBJECT_WRITE          (1U << 12)
#define HHSM_PERM_CRYPTO_USE            (1U << 13)
#define HHSM_PERM_KEY_MANAGE            (1U << 14)
#define HHSM_PERM_BACKUP                (1U << 15)
#define HHSM_PERM_ALL                   (0xFFFFFFFFU)
#define HHSM_PERM_REQUIRES_RW           (HHSM_PERM_TOKEN_UNINIT | \
                                         HHSM_PERM_SO_PIN_CHANGE | \
                                         HHSM_PERM_USER_PIN_SET | \
                                         HHSM_PERM_USER_PIN_CHANGE | \
                                         HHSM_PERM_USER_PIN_UNBLOCK | \
                                         HHSM_PERM_FACTORY_RESET | \
                                         HHSM_PERM_OBJECT_WRITE | \
                                         HHSM_PERM_CRYPTO_USE | \
                                         HHSM_PERM_KEY_MANAGE | \
                                         HHSM_PERM_BACKUP)

#define HHSM_SESSION_FLAG_READ_WRITE    (1U << 0)
#define HHSM_SESSION_FLAG_MASK          (HHSM_SESSION_FLAG_READ_WRITE)

#define HHSM_SLOT_FLAG_TOKEN_PRESENT    (1U << 0)

#define HHSM_TOKEN_FLAG_INITIALIZED     (1U << 0)
#define HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED (1U << 1)
#define HHSM_TOKEN_FLAG_USER_PIN_LOCKED (1U << 2)
#define HHSM_TOKEN_FLAG_SO_PIN_LOCKED   (1U << 3)
#define HHSM_TOKEN_FLAG_LOGIN_REQUIRED  (1U << 4)

typedef enum hhsm_session_state
{
    HHSM_SESSION_STATE_CLOSED = 0,
    HHSM_SESSION_STATE_OPEN = 1,
    HHSM_SESSION_STATE_LOGGED_IN = 2,
    HHSM_SESSION_STATE_EXPIRED = 3
} hhsm_session_state_t;

typedef enum hhsm_operation_kind
{
    HHSM_OPERATION_KIND_NONE = 0,
    HHSM_OPERATION_KIND_ADMIN = 1,
    HHSM_OPERATION_KIND_OBJECT = 2,
    HHSM_OPERATION_KIND_SIGN = 3,
    HHSM_OPERATION_KIND_VERIFY = 4,
    HHSM_OPERATION_KIND_ENCRYPT = 5,
    HHSM_OPERATION_KIND_DECRYPT = 6,
    HHSM_OPERATION_KIND_DIGEST = 7,
    HHSM_OPERATION_KIND_DERIVE = 8,
    HHSM_OPERATION_KIND_WRAP = 9,
    HHSM_OPERATION_KIND_UNWRAP = 10,
    HHSM_OPERATION_KIND_RANDOM = 11,
    HHSM_OPERATION_KIND_CUSTOM = 0x1000
} hhsm_operation_kind_t;

typedef enum hhsm_operation_state
{
    HHSM_OPERATION_NONE = 0,
    HHSM_OPERATION_PENDING = 1,
    HHSM_OPERATION_COMPLETED = 2,
    HHSM_OPERATION_FAILED = 3,
    HHSM_OPERATION_CANCELLED = 4,
    HHSM_OPERATION_TIMED_OUT = 5
} hhsm_operation_state_t;

typedef enum hhsm_audit_event_type
{
    HHSM_AUDIT_EVENT_NONE = 0,
    HHSM_AUDIT_EVENT_TOKEN_INIT = 1,
    HHSM_AUDIT_EVENT_TOKEN_UNINIT = 2,
    HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET = 3,
    HHSM_AUDIT_EVENT_SESSION_OPEN = 4,
    HHSM_AUDIT_EVENT_SESSION_CLOSE = 5,
    HHSM_AUDIT_EVENT_SESSION_LOGIN = 6,
    HHSM_AUDIT_EVENT_SESSION_LOGOUT = 7,
    HHSM_AUDIT_EVENT_SESSION_EXPIRED = 8,
    HHSM_AUDIT_EVENT_SO_PIN_CHANGE = 9,
    HHSM_AUDIT_EVENT_USER_PIN_SET = 10,
    HHSM_AUDIT_EVENT_USER_PIN_CHANGE = 11,
    HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK = 12,
    HHSM_AUDIT_EVENT_AUTH_FAILURE = 13,
    HHSM_AUDIT_EVENT_ACCESS_DENIED = 14,
    HHSM_AUDIT_EVENT_OPERATION_SUBMIT = 15,
    HHSM_AUDIT_EVENT_OPERATION_CANCEL = 16,
    HHSM_AUDIT_EVENT_OBJECT_CREATE = 17,
    HHSM_AUDIT_EVENT_OBJECT_IMPORT = 18,
    HHSM_AUDIT_EVENT_OBJECT_DESTROY = 19,
    HHSM_AUDIT_EVENT_OBJECT_COPY = 20,
    HHSM_AUDIT_EVENT_OBJECT_ROTATE = 21,
    HHSM_AUDIT_EVENT_OBJECT_UPDATE = 22,
    HHSM_AUDIT_EVENT_OBJECT_EXPORT = 23,
    HHSM_AUDIT_EVENT_OBJECT_WRAP = 24,
    HHSM_AUDIT_EVENT_OBJECT_UNWRAP = 25,
    HHSM_AUDIT_EVENT_OBJECT_USE = 26,
    HHSM_AUDIT_EVENT_STATE_UPDATE = 27,
    HHSM_AUDIT_EVENT_BACKUP_EXPORT = 28,
    HHSM_AUDIT_EVENT_BACKUP_RESTORE = 29,
    HHSM_AUDIT_EVENT_PERSISTENCE_LOAD = 30,
    HHSM_AUDIT_EVENT_PERSISTENCE_STORE = 31,
    HHSM_AUDIT_EVENT_POLICY_DENIED = 32
} hhsm_audit_event_type_t;

/* 审计事件仅包含标识与结果，不包含PIN、密钥、明文或任何秘密派生物。 */
typedef struct hhsm_audit_event
{
    uint32_t struct_size;
    uint32_t event;
    hhsm_error_t result;
    hhsm_role_t role;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
    hhsm_session_id_t session_id;
    hhsm_object_id_t object_id;
    uint64_t time_ms;
} hhsm_audit_event_t;

typedef void *(*hhsm_alloc_callback_t)(size_t size,void *usr);
typedef void (*hhsm_free_callback_t)(void *ptr,void *usr);
typedef void (*hhsm_lock_callback_t)(void *usr);
typedef void (*hhsm_unlock_callback_t)(void *usr);
typedef uint64_t (*hhsm_time_callback_t)(void *usr);
typedef void (*hhsm_sleep_callback_t)(uint64_t ms,void *usr);
typedef void (*hhsm_audit_callback_t)(void *usr,const hhsm_audit_event_t *event);

/*
 * 运行时配置。回调在创建上下文时复制保存：
 *  - lock/unlock必须成对提供，否则创建失败；均不提供时使用hdefaults默认递归互斥。
 *  - alloc/free必须成对提供；均不提供时使用hdefaults默认内存接口。
 *  - time_ms不提供时使用hdefaults_tick_get（毫秒）；sleep_ms不提供时为空操作。
 *  - 所有回调均不得在HSM内部锁持有期间被调用；审计回调允许重入查询类接口。
 */
typedef struct hhsm_runtime_config
{
    uint32_t struct_size;
    void *lock_usr;
    hhsm_lock_callback_t lock;
    hhsm_unlock_callback_t unlock;
    void *time_usr;
    hhsm_time_callback_t time_ms;
    hhsm_sleep_callback_t sleep_ms;
    void *mem_usr;
    hhsm_alloc_callback_t alloc;
    hhsm_free_callback_t free;
    void *audit_usr;
    hhsm_audit_callback_t audit;
} hhsm_runtime_config_t;

typedef struct hhsm_provider_info
{
    uint32_t struct_size;
    uint32_t abi_version;
    uint64_t capabilities;
    uint32_t slot_count;
    uint32_t reserved;
    char name[HHSM_PROVIDER_NAME_MAX];
    char manufacturer[HHSM_MANUFACTURER_MAX];
    char model[HHSM_MODEL_MAX];
    char version[HHSM_VERSION_MAX];
} hhsm_provider_info_t;

typedef struct hhsm_slot_info
{
    uint32_t struct_size;
    uint32_t flags;
    hhsm_slot_id_t slot_id;
    char description[HHSM_DESCRIPTION_MAX];
    char manufacturer[HHSM_MANUFACTURER_MAX];
} hhsm_slot_info_t;

typedef struct hhsm_token_info
{
    uint32_t struct_size;
    uint32_t flags;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
    uint64_t capabilities;
    uint32_t min_pin_length;
    uint32_t max_pin_length;
    uint32_t pin_max_tries;
    uint32_t user_pin_retries_left;
    uint32_t so_pin_retries_left;
    uint32_t reserved;
    char label[HHSM_LABEL_MAX];
    char manufacturer[HHSM_MANUFACTURER_MAX];
    char model[HHSM_MODEL_MAX];
} hhsm_token_info_t;

typedef struct hhsm_session_open_params
{
    uint32_t struct_size;
    uint32_t flags;
    hhsm_slot_id_t slot_id;
} hhsm_session_open_params_t;

typedef struct hhsm_session_info
{
    uint32_t struct_size;
    hhsm_session_state_t state;
    hhsm_role_t role;
    uint32_t flags;
    hhsm_session_id_t session_id;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
} hhsm_session_info_t;

typedef struct hhsm_operation_request
{
    uint32_t struct_size;
    hhsm_operation_kind_t kind;
    uint32_t flags;
    hhsm_slot_id_t slot_id;
    hhsm_session_id_t session_id;
    uint64_t timeout_ms;
    const uint8_t *input;
    size_t input_length;
    uint8_t *output;
    size_t output_capacity;
    size_t *output_length;
} hhsm_operation_request_t;

typedef struct hhsm_operation_status
{
    uint32_t struct_size;
    hhsm_operation_state_t state;
    hhsm_error_t result;
    uint32_t progress;
} hhsm_operation_status_t;

/* 公共工具接口。 */
const char *hhsm_error_string(hhsm_error_t error);
void hhsm_secure_zero(void *buffer,size_t length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_TYPES_H__
