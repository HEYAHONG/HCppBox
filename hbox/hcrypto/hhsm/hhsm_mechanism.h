/***************************************************************
 * Name:      hhsm_mechanism.h
 * Purpose:   声明HBox HSM密码机制参数、查询与多段操作接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_MECHANISM_H__
#define __HHSM_MECHANISM_H__
#include "hhsm_types.h"
#include "../hx509/hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HHSM_MECHANISM_ABI_VERSION             (1U)

/* 机制信息标志。弱/旧算法默认策略关闭，需provider显式启用。 */
#define HHSM_MECH_FLAG_NONE                    (0U)
#define HHSM_MECH_FLAG_WEAK                    (1U << 0)
#define HHSM_MECH_FLAG_LEGACY                  (1U << 1)
#define HHSM_MECH_FLAG_KEYED                   (1U << 2)
#define HHSM_MECH_FLAG_ASYMMETRIC              (1U << 3)
#define HHSM_MECH_FLAG_CIPHER                  (1U << 4)
#define HHSM_MECH_FLAG_AEAD                    (1U << 5)
#define HHSM_MECH_FLAG_DIGEST                  (1U << 6)
#define HHSM_MECH_FLAG_XOF                     (1U << 7)
#define HHSM_MECH_FLAG_MAC                     (1U << 8)
#define HHSM_MECH_FLAG_KDF                     (1U << 9)
#define HHSM_MECH_FLAG_DRBG                    (1U << 10)
#define HHSM_MECH_FLAG_SIGNATURE               (1U << 11)
#define HHSM_MECH_FLAG_STREAMING               (1U << 12)
#define HHSM_MECH_FLAG_RANDOM                  (1U << 13)
#define HHSM_MECH_FLAG_AGREEMENT               (1U << 14)
#define HHSM_MECH_FLAG_KEM                     (1U << 15)
#define HHSM_MECH_FLAG_HPKE                    (1U << 16)
#define HHSM_MECH_FLAG_STATEFUL                (1U << 17)
#define HHSM_MECH_FLAG_POST_QUANTUM            (1U << 18)

/* provider机制策略标志（hhsm_soft_config_t/hhsm_mock_config_t追加字段）。 */
#ifndef HHSM_MECHANISM_POLICY_DEFAULT
#define HHSM_MECHANISM_POLICY_DEFAULT          (0U)
#endif
#define HHSM_MECHANISM_POLICY_ALLOW_WEAK       (1U << 0)
#define HHSM_MECHANISM_POLICY_ALLOW_LEGACY     (1U << 1)
#define HHSM_MECHANISM_POLICY_MASK             (HHSM_MECHANISM_POLICY_ALLOW_WEAK | \
                                                 HHSM_MECHANISM_POLICY_ALLOW_LEGACY)

/* 机制参数标志。 */
#define HHSM_PARAM_FLAG_NONE                   (0U)
#define HHSM_PARAM_FLAG_RAW_SIGNATURE          (1U << 0)
#define HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT      (1U << 1)
#define HHSM_PARAM_FLAG_DETERMINISTIC          (1U << 2)
#define HHSM_PARAM_FLAG_MASK                   (HHSM_PARAM_FLAG_RAW_SIGNATURE | \
                                                 HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT | \
                                                 HHSM_PARAM_FLAG_DETERMINISTIC)

/* 机制允许的操作类型位图：bit(kind)。 */
#define HHSM_MECH_KIND_BIT(kind)               (UINT64_C(1) << (uint32_t)(kind))

typedef enum hhsm_hash_algorithm
{
    HHSM_HASH_NONE = 0,
    HHSM_HASH_MD2,
    HHSM_HASH_MD4,
    HHSM_HASH_MD5,
    HHSM_HASH_SHA1,
    HHSM_HASH_SHA224,
    HHSM_HASH_SHA256,
    HHSM_HASH_SHA384,
    HHSM_HASH_SHA512,
    HHSM_HASH_SHA512_224,
    HHSM_HASH_SHA512_256,
    HHSM_HASH_SHA3_224,
    HHSM_HASH_SHA3_256,
    HHSM_HASH_SHA3_384,
    HHSM_HASH_SHA3_512,
    HHSM_HASH_SHAKE128,
    HHSM_HASH_SHAKE256,
    HHSM_HASH_SM3,
    HHSM_HASH_RIPEMD160,
    HHSM_HASH_MDC2,
    HHSM_HASH_WHIRLPOOL,
    HHSM_HASH_BLAKE2B,
    HHSM_HASH_BLAKE2S,
    HHSM_HASH_CSHAKE128,
    HHSM_HASH_CSHAKE256,
    HHSM_HASH_TURBOSHAKE128,
    HHSM_HASH_TURBOSHAKE256,
    HHSM_HASH_KT128,
    HHSM_HASH_KT256,
    HHSM_HASH_STREEBOG256,
    HHSM_HASH_STREEBOG512,
    HHSM_HASH_ASCON256,
    HHSM_HASH_NULL
} hhsm_hash_algorithm_t;

typedef enum hhsm_curve
{
    HHSM_CURVE_NONE = 0,
    /* prime field */
    HHSM_CURVE_SECP112R1 = 1,
    HHSM_CURVE_SECP112R2,
    HHSM_CURVE_SECP128R1,
    HHSM_CURVE_SECP128R2,
    HHSM_CURVE_SECP160K1,
    HHSM_CURVE_SECP160R1,
    HHSM_CURVE_SECP160R2,
    HHSM_CURVE_BRAINPOOL_P160R1,
    HHSM_CURVE_SECP192K1,
    HHSM_CURVE_SECP192R1,
    HHSM_CURVE_PRIME192V1,
    HHSM_CURVE_PRIME192V2,
    HHSM_CURVE_PRIME192V3,
    HHSM_CURVE_BRAINPOOL_P192R1,
    HHSM_CURVE_SECP224K1,
    HHSM_CURVE_SECP224R1,
    HHSM_CURVE_BRAINPOOL_P224R1,
    HHSM_CURVE_PRIME239V1,
    HHSM_CURVE_PRIME239V2,
    HHSM_CURVE_PRIME239V3,
    HHSM_CURVE_SECP256K1,
    HHSM_CURVE_P256,
    HHSM_CURVE_BRAINPOOL_P256R1,
    HHSM_CURVE_BRAINPOOL_P320R1,
    HHSM_CURVE_SECP384R1,
    HHSM_CURVE_BRAINPOOL_P384R1,
    HHSM_CURVE_BRAINPOOL_P512R1,
    HHSM_CURVE_P521,
    /* binary field */
    HHSM_CURVE_SECT113R1 = 0x100,
    HHSM_CURVE_SECT113R2,
    HHSM_CURVE_SECT131R1,
    HHSM_CURVE_SECT131R2,
    HHSM_CURVE_SECT163K1,
    HHSM_CURVE_SECT163R1,
    HHSM_CURVE_SECT233K1,
    HHSM_CURVE_SECT233R1,
    HHSM_CURVE_SECT283K1,
    HHSM_CURVE_SECT283R1,
    HHSM_CURVE_SECT409K1,
    HHSM_CURVE_SECT409R1,
    HHSM_CURVE_SECT571K1,
    HHSM_CURVE_SECT571R1,
    HHSM_CURVE_C2PNB163V1,
    HHSM_CURVE_C2PNB163V2,
    HHSM_CURVE_C2PNB163V3,
    HHSM_CURVE_C2PNB176V1,
    HHSM_CURVE_C2TNB191V1,
    HHSM_CURVE_C2TNB191V2,
    HHSM_CURVE_C2TNB191V3,
    HHSM_CURVE_C2PNB208W1,
    HHSM_CURVE_C2TNB239V1,
    HHSM_CURVE_C2TNB239V2,
    HHSM_CURVE_C2TNB239V3,
    HHSM_CURVE_C2PNB272W1,
    HHSM_CURVE_C2PNB304W1,
    HHSM_CURVE_C2TNB359V1,
    HHSM_CURVE_C2PNB368W1,
    HHSM_CURVE_C2TNB431R1,
    /* GOST R 34.10-2012 */
    HHSM_CURVE_GC256A = 0x200,
    HHSM_CURVE_GC256B,
    HHSM_CURVE_GC256C,
    HHSM_CURVE_GC256D,
    HHSM_CURVE_GC512A,
    HHSM_CURVE_GC512B,
    HHSM_CURVE_GC512C,
    /* 蒙哥马利曲线与FFDHE组 */
    HHSM_CURVE_X25519 = 0x300,
    HHSM_CURVE_X448,
    HHSM_CURVE_FFDHE2048 = 0x400,
    HHSM_CURVE_FFDHE3072,
    HHSM_CURVE_FFDHE4096,
    HHSM_CURVE_FFDHE6144,
    HHSM_CURVE_FFDHE8192
} hhsm_curve_t;

typedef enum hhsm_eddsa_variant
{
    HHSM_EDDSA_VARIANT_DEFAULT = 0,
    HHSM_EDDSA_VARIANT_PURE,
    HHSM_EDDSA_VARIANT_CTX,
    HHSM_EDDSA_VARIANT_PH
} hhsm_eddsa_variant_t;

typedef enum hhsm_eddsa_algorithm
{
    HHSM_EDDSA_ED25519 = 0,
    HHSM_EDDSA_ED448 = 1
} hhsm_eddsa_algorithm_t;

/* 后量子KEM参数集（params.variant，0使用各机制默认参数集）。 */
typedef enum hhsm_mlkem_variant
{
    HHSM_MLKEM_DEFAULT = 0,
    HHSM_MLKEM_512 = 1,
    HHSM_MLKEM_768 = 2,
    HHSM_MLKEM_1024 = 3
} hhsm_mlkem_variant_t;

typedef enum hhsm_frodokem_variant
{
    HHSM_FRODOKEM_DEFAULT = 0,
    HHSM_FRODOKEM_640_AES = 1,
    HHSM_FRODOKEM_640_SHAKE = 2,
    HHSM_FRODOKEM_976_AES = 3,
    HHSM_FRODOKEM_976_SHAKE = 4,
    HHSM_FRODOKEM_1344_AES = 5,
    HHSM_FRODOKEM_1344_SHAKE = 6
} hhsm_frodokem_variant_t;

typedef enum hhsm_sntrup_variant
{
    HHSM_SNTRUP_DEFAULT = 0,
    HHSM_SNTRUP_761 = 1,
    HHSM_SNTRUP_857 = 2
} hhsm_sntrup_variant_t;

typedef enum hhsm_hybrid_kem_variant
{
    HHSM_HYBRID_DEFAULT = 0,
    HHSM_HYBRID_SECP256R1_MLKEM512 = 1,
    HHSM_HYBRID_SECP256R1_MLKEM768 = 2,
    HHSM_HYBRID_SECP384R1_MLKEM1024 = 3,
    HHSM_HYBRID_MLKEM1024_X448 = 4,
    HHSM_HYBRID_CURVESM2_MLKEM768 = 5,
    HHSM_HYBRID_X25519_MLKEM768 = 6,
    HHSM_HYBRID_MLKEM512_X25519 = 7
} hhsm_hybrid_kem_variant_t;

/* 后量子签名参数集（params.variant）。 */
typedef enum hhsm_mldsa_variant
{
    HHSM_MLDSA_DEFAULT = 0,
    HHSM_MLDSA_44 = 1,
    HHSM_MLDSA_65 = 2,
    HHSM_MLDSA_87 = 3
} hhsm_mldsa_variant_t;

typedef enum hhsm_slhdsa_variant
{
    HHSM_SLHDSA_DEFAULT = 0,
    HHSM_SLHDSA_SHA2_128S = 1,
    HHSM_SLHDSA_SHA2_128F = 2,
    HHSM_SLHDSA_SHA2_192S = 3,
    HHSM_SLHDSA_SHA2_192F = 4,
    HHSM_SLHDSA_SHA2_256S = 5,
    HHSM_SLHDSA_SHA2_256F = 6,
    HHSM_SLHDSA_SHAKE_128S = 7,
    HHSM_SLHDSA_SHAKE_128F = 8,
    HHSM_SLHDSA_SHAKE_192S = 9,
    HHSM_SLHDSA_SHAKE_192F = 10,
    HHSM_SLHDSA_SHAKE_256S = 11,
    HHSM_SLHDSA_SHAKE_256F = 12
} hhsm_slhdsa_variant_t;

typedef enum hhsm_falcon_variant
{
    HHSM_FALCON_DEFAULT = 0,
    HHSM_FALCON_512 = 1,
    HHSM_FALCON_1024 = 2
} hhsm_falcon_variant_t;

/* ML-DSA签名模式（params.mode）。 */
#define HHSM_SIGNATURE_MODE_PURE               (0U)
#define HHSM_SIGNATURE_MODE_PREHASH            (1U)
#define HHSM_SIGNATURE_MODE_EXTERNAL_MU        (2U)

/* 有状态签名最大HSS层数（与hlms.h一致）。 */
#define HHSM_HSS_MAX_LEVELS                    (8U)

/*
 * 机制参数（所有可外部提供的数据均在本结构调用期间有效）。
 * 机制类型/操作类型在params中必须显式指定（hhsm_object_use中kind可取自request）。
 * 验签/验MAC输入标签使用tag/tag_length；AEAD/MAC加密标签可写入tag_out或追加到最终输出。
 * 变长输出机制（XOF/KDF/DRBG/RNG/Blake2/KMAC）通过output_length指定长度。
 */
struct hhsm_mechanism_params
{
    uint32_t struct_size;
    uint32_t flags;
    hhsm_mechanism_t mechanism;
    hhsm_operation_kind_t kind;
    hhsm_hash_algorithm_t hash;                 /**< 摘要/MGF/PRF默认摘要 */
    hhsm_hash_algorithm_t mgf_hash;             /**< PSS/ OAEP MGF摘要，NONE跟随hash */
    hhsm_hash_algorithm_t prf_hash;             /**< 复合KDF PRF摘要 */
    hhsm_curve_t curve;                         /**< EC/GOST曲线 */
    uint32_t variant;                           /**< EdDSA变体/复合机制细分参数 */
    uint32_t algorithm;                         /**< EdDSA算法(HHSM_EDDSA_ED25519/ED448)等细分算法 */
    uint32_t domain;                            /**< TurboSHAKE域分离字节 */
    uint32_t public_exponent;                   /**< RSA公钥指数，0默认65537 */
    uint32_t iterations;                        /**< KDF/DRBG迭代次数 */
    uint32_t memory_cost;                       /**< Argon2内存(KiB) */
    uint32_t parallelism;                       /**< Argon2并行度 */
    uint32_t r;                                 /**< scrypt r等 */
    uint32_t p;                                 /**< scrypt p等 */
    uint32_t effective_bits;                    /**< RC2有效位数等 */
    uint32_t label_value;                       /**< SRTP label等整数参数 */
    uint32_t kdr;                               /**< SRTP kdr */
    uint32_t mode;                              /**< 复合KDF模式 */
    uint32_t include_length;                    /**< KDF是否包含长度前缀等布尔参数 */
    uint32_t raw_value;                         /**< 复合KDF保留整数参数 */
    uint32_t counter;                           /**< ChaCha20/Salsa20初始计数器 */
    uint64_t n;                                 /**< scrypt N等 */
    size_t key_bits;                            /**< 生成密钥位宽 */
    size_t q_bits;                              /**< DSA q位宽 */
    size_t output_length;                       /**< XOF/KDF/DRBG/随机输出长度 */
    size_t tag_size;                            /**< AEAD标签长度，0默认最大 */
    size_t pss_salt_length;                     /**< PSS盐长度（配合显式标志） */
    const uint8_t *nonce;
    size_t nonce_length;
    const uint8_t *iv;
    size_t iv_length;
    const uint8_t *aad;
    size_t aad_length;
    const uint8_t *tag;                         /**< AEAD/MAC验证输入标签 */
    size_t tag_length;
    uint8_t *tag_out;                           /**< 一次性AEAD/MAC输出标签 */
    size_t tag_out_capacity;
    size_t *tag_out_length;
    uint8_t *shared_secret;                     /**< RSASVE封装/解封装共享秘密输出 */
    size_t shared_secret_capacity;
    size_t *shared_secret_length;
    const uint8_t *salt;
    size_t salt_length;
    const uint8_t *info;
    size_t info_length;
    const uint8_t *label;
    size_t label_length;
    const uint8_t *context;                     /**< EdDSA上下文 */
    size_t context_length;
    const uint8_t *id;                          /**< SM2用户标识 */
    size_t id_length;
    const uint8_t *custom;                      /**< KMAC/cSHAKE/KT定制字符串 */
    size_t custom_length;
    const uint8_t *pss_salt;                    /**< 确定性PSS盐（可为空） */
    const uint8_t *secret;
    size_t secret_length;
    const uint8_t *ad;
    size_t ad_length;
    const uint8_t *nonce2;                      /**< IKEv2 Nr等第二随机数 */
    size_t nonce2_length;
    const uint8_t *info2;
    size_t info2_length;
    const uint8_t *info3;
    size_t info3_length;
    const uint8_t *spii;                        /**< IKEv2发起方SPI */
    size_t spii_length;
    const uint8_t *spir;                        /**< IKEv2响应方SPI */
    size_t spir_length;
    const uint8_t *dh_p;                        /**< DH素数p(静态DH参数) */
    size_t dh_p_length;
    const uint8_t *dh_g;                        /**< DH生成元g */
    size_t dh_g_length;
    const uint8_t *dh_q;                        /**< DH子群阶q(可选) */
    size_t dh_q_length;
    const uint8_t *ukm;                         /**< GOST VKO UKM */
    size_t ukm_length;
    uint32_t hpke_kem;                          /**< HPKE KEM标识，0跟随curve */
    uint32_t hpke_kdf;                          /**< HPKE KDF标识，0跟随hash */
    uint32_t hpke_aead;                         /**< HPKE AEAD标识 */
    uint32_t hpke_mode;                         /**< HPKE模式，0为base */
    /* 以下为后量子/有状态签名追加字段。 */
    const uint8_t *seed;                        /**< 确定性密钥生成种子/coins */
    size_t seed_length;
    const uint8_t *randomizer;                  /**< 确定性签名/封装随机数/coins */
    size_t randomizer_length;
    const uint8_t *mu;                          /**< ML-DSA外部mu值(64字节) */
    size_t mu_length;
    uint32_t lms_type;                          /**< LMS类型(0默认) */
    uint32_t ots_type;                          /**< LM-OTS类型(0默认) */
    uint32_t hss_levels;                        /**< HSS层数(0默认) */
    uint32_t hss_lms_types[HHSM_HSS_MAX_LEVELS]; /**< HSS各级LMS类型 */
    uint32_t hss_ots_types[HHSM_HSS_MAX_LEVELS]; /**< HSS各级LM-OTS类型 */
};

typedef struct hhsm_mechanism_info
{
    uint32_t struct_size;
    uint32_t flags;
    hhsm_mechanism_t mechanism;
    uint64_t supported_kinds;
    size_t min_key_length;
    size_t max_key_length;
    size_t block_size;
    size_t iv_length;
    size_t tag_length;
    size_t output_length;
} hhsm_mechanism_info_t;

void hhsm_mechanism_params_init(hhsm_mechanism_params_t *params);

/* 机制信息与hx509签名算法映射。 */
hhsm_error_t hhsm_provider_get_mechanism_info(hhsm_provider_t *provider,hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info);
hhsm_error_t hhsm_signature_algorithm_to_mechanism(hx509_signature_algorithm_t algorithm,hhsm_mechanism_t *mechanism,hhsm_hash_algorithm_t *hash);
hhsm_error_t hhsm_mechanism_to_signature_algorithm(const hhsm_mechanism_params_t *params,hx509_signature_algorithm_t *algorithm);
hhsm_error_t hhsm_mechanism_params_from_signature_algorithm(hx509_signature_algorithm_t algorithm,hhsm_mechanism_params_t *params);

/* 导出非对称密钥对象的公开部分（不暴露私钥）。 */
hhsm_error_t hhsm_object_export_public_key(hhsm_object_t *object,uint8_t *output,size_t output_capacity,size_t *output_length);

/*
 * 多段操作上下文：init/open -> update(可选多次) -> final(输出摘要/MAC/标签/签名/密钥材料)。
 * 摘要/XOF/分组与流密码/MAC/AEAD及需要缓冲的一次性机制均支持update分段；
 * 失败关闭，final失败或abort后不得产生有效输出。
 */
hhsm_error_t hhsm_mechanism_operation_open(hhsm_session_t *session,hhsm_object_t *key,
        const hhsm_mechanism_params_t *params,hhsm_mechanism_operation_t **out_operation);
hhsm_error_t hhsm_mechanism_operation_update(hhsm_mechanism_operation_t *operation,
        const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mechanism_operation_final(hhsm_mechanism_operation_t *operation,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mechanism_operation_abort(hhsm_mechanism_operation_t *operation);

/*
 * HPKE（RFC 9180）：复用hhpke的KEM/KDF/AEAD套件与base/psk/auth/auth_psk模式。
 * 密钥对象可使用HHSM_MECH_HPKE或兼容的KEM/X25519/X448/P曲线密钥。
 */
#define HHSM_HPKE_MODE_BASE                    (0U)
#define HHSM_HPKE_MODE_PSK                     (1U)
#define HHSM_HPKE_MODE_AUTH                    (2U)
#define HHSM_HPKE_MODE_AUTH_PSK                (3U)
#define HHSM_HPKE_KEM_P256                     (0x0010U)
#define HHSM_HPKE_KEM_P384                     (0x0011U)
#define HHSM_HPKE_KEM_P521                     (0x0012U)
#define HHSM_HPKE_KEM_X25519                   (0x0020U)
#define HHSM_HPKE_KEM_X448                     (0x0021U)
#define HHSM_HPKE_KDF_SHA256                   (0x0001U)
#define HHSM_HPKE_KDF_SHA384                   (0x0002U)
#define HHSM_HPKE_KDF_SHA512                   (0x0003U)
#define HHSM_HPKE_AEAD_AES128_GCM              (0x0001U)
#define HHSM_HPKE_AEAD_AES256_GCM              (0x0002U)
#define HHSM_HPKE_AEAD_CHACHA20_POLY1305       (0x0003U)
#define HHSM_HPKE_AEAD_EXPORT_ONLY             (0xFFFFU)

typedef struct hhsm_hpke_params
{
    uint32_t struct_size;
    uint32_t mode;
    uint32_t kem_id;
    uint32_t kdf_id;
    uint32_t aead_id;
    const uint8_t *info;
    size_t info_length;
    const uint8_t *psk;
    size_t psk_length;
    const uint8_t *psk_id;
    size_t psk_id_length;
} hhsm_hpke_params_t;

void hhsm_hpke_params_init(hhsm_hpke_params_t *params);
hhsm_error_t hhsm_hpke_sender_setup(hhsm_session_t *session,hhsm_object_t *recipient_public_key,
        hhsm_object_t *sender_private_key,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length,
        hhsm_hpke_context_t **out_context);
hhsm_error_t hhsm_hpke_receiver_setup(hhsm_session_t *session,hhsm_object_t *recipient_private_key,
        hhsm_object_t *sender_public_key,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length,hhsm_hpke_context_t **out_context);
hhsm_error_t hhsm_hpke_seal(hhsm_hpke_context_t *context,
        const uint8_t *aad,size_t aad_length,
        const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length);
hhsm_error_t hhsm_hpke_open(hhsm_hpke_context_t *context,
        const uint8_t *aad,size_t aad_length,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length);
/* output_length入参为期望导出长度(0表示output_capacity)，成功时写入实际长度。 */
hhsm_error_t hhsm_hpke_export(hhsm_hpke_context_t *context,
        const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_hpke_close(hhsm_hpke_context_t *context);

/*
 * 有状态签名（LMS/HSS/XMSS）能力与状态查询：
 * 签名状态通过HSM-05原子状态/持久化/CAS接口推进，旧接口不得伪造无状态签名。
 * leaf_index为下一次签名使用的叶序号，max_leaves为总叶数，exhausted表示耗尽。
 */
struct hhsm_stateful_signature_info
{
    uint32_t struct_size;
    hhsm_mechanism_t mechanism;
    uint32_t variant;
    uint32_t leaf_index;
    uint32_t max_leaves;
    uint64_t state_generation;
    bool exhausted;
    bool failed;
};

bool hhsm_mechanism_is_stateful(hhsm_mechanism_t mechanism);
bool hhsm_mechanism_is_post_quantum(hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_object_stateful_sign(hhsm_object_t *object,
        const hhsm_object_operation_request_t *request);
hhsm_error_t hhsm_object_stateful_signature_info(hhsm_object_t *object,
        hhsm_stateful_signature_info_t *info);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_MECHANISM_H__
