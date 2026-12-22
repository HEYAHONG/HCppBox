/***************************************************************
 * Name:      hhsm_mechanism_internal.h
 * Purpose:   声明hhsm机制元数据、策略与共享密码引擎内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_MECHANISM_INTERNAL_H__
#define __HHSM_MECHANISM_INTERNAL_H__
#include "hhsm_internal.h"
#include "hhsm_object_internal.h"
#include "hhsm_mechanism.h"
#include "../hblockmode.h"
#include "../haead.h"

#define HHSM_MECH_CONTEXT_MAGIC     (0x48484D43UL) /* "HHMC" */
#define HHSM_MECH_MAX_OWNED_BUFFERS (32U)

typedef union hhsm_mech_hash_ctx
{
    hmd2_context_t md2;
    hmd4_context_t md4;
    hmd5_context_t md5;
    hmdc2_context_t mdc2;
    hsha1_context_t sha1;
    hsha2_sha224_context_t sha224;
    hsha2_sha256_context_t sha256;
    hsha2_sha384_context_t sha384;
    hsha2_sha512_context_t sha512;
    hsha3_context_t sha3;
    hblake2b_context_t blake2b;
    hblake2s_context_t blake2s;
    hcshake_context_t cshake;
    hturboshake_context_t turboshake;
    hkt_context_t kt;
    hwhirlpool_context_t whirlpool;
    hripemd160_context_t ripemd160;
    hsm3_context_t sm3;
    hnull_digest_context_t null_digest;
    hascon_hash256_context_t ascon_hash256;
    hstreebog_context_t streebog;
} hhsm_mech_hash_ctx_t;

typedef union hhsm_mech_hmac_ctx
{
    hhmac_md4_context_t md4;
    hhmac_md5_context_t md5;
    hhmac_sha1_context_t sha1;
    hhmac_sha2_sha224_context_t sha224;
    hhmac_sha2_sha256_context_t sha256;
    hhmac_sha2_sha384_context_t sha384;
    hhmac_sha2_sha512_context_t sha512;
    hhmac_sha3_224_context_t sha3_224;
    hhmac_sha3_256_context_t sha3_256;
    hhmac_sha3_384_context_t sha3_384;
    hhmac_sha3_512_context_t sha3_512;
    hhmac_sm3_context_t sm3;
    hhmac_ripemd160_context_t ripemd160;
    hhmac_gost3411_2012_256_context_t streebog256;
    hhmac_gost3411_2012_512_context_t streebog512;
} hhsm_mech_hmac_ctx_t;

typedef struct hhsm_mech_hash_state
{
    hhsm_hash_algorithm_t hash;
    size_t digest_length;
    size_t output_length;
    unsigned int domain;
    bool xof;
    bool started;
    hhsm_mech_hash_ctx_t ctx;
} hhsm_mech_hash_state_t;

typedef struct hhsm_mech_mac_state
{
    hhsm_mechanism_t mechanism;
    size_t output_length;
    size_t digest_length;
    bool use_hmac;
    bool use_cmac;
    bool use_cmac_des3;
    bool use_gmac;
    bool use_kmac128;
    bool use_kmac256;
    bool use_poly1305;
    bool use_siphash;
    bool use_siphash13;
    hhsm_mech_hmac_ctx_t hmac;
    hcmac_context_t cmac;
    hcmac_des3_context_t cmac_des3;
    hgmac_context_t gmac;
    hkmac_context_t kmac;
    hpoly1305_context_t poly1305;
    hsiphash_context_t siphash;
} hhsm_mech_mac_state_t;

typedef struct hhsm_mech_cipher_state
{
    hhsm_mechanism_t mechanism;
    size_t block_size;
    bool encrypt;
    size_t num;
    uint8_t iv[16];
    uint8_t block[16];
    size_t block_used;
    bool straddle;
    uint8_t tweak[16];
    size_t tag_size;
    size_t key_length;
    union
    {
        struct { haes_key_t enc; haes_key_t dec; } aes;
        haes_xts_context_t aes_xts;
        haes_ocb_context_t aes_ocb;
        haes_siv_context_t aes_siv;
        haes_gcm_siv_context_t aes_gcm_siv;
        haes_eax_context_t aes_eax;
        hccm_context_t aes_ccm;
        hascon_aead128_context_t ascon;
        haria_context_t aria;
        haria_ccm_context_t aria_ccm;
        hcamellia_context_t camellia;
        struct { hsm4_key_t enc; hsm4_key_t dec; } sm4;
        hsm4_xts_context_t sm4_xts;
        hsm4_ccm_context_t sm4_ccm;
        hdes_key_t des;
        hdes3_key_t des3;
        hdesx_key_t desx;
        hblowfish_key_t blowfish;
        hcast5_key_t cast5;
        hidea_key_t idea;
        hrc2_context_t rc2;
        hrc5_key_t rc5;
        hseed_key_t seed;
        hserpent_context_t serpent;
        htwofish_context_t twofish;
        hrc4_context_t rc4;
        hrc4_hmac_md5_context_t rc4_hmac;
        hchacha20_context_t chacha20;
        hsalsa20_context_t salsa20;
        hgost_block_context_t gost;
        hgost28147_cnt_context_t gost28147_cnt;
    } ctx;
} hhsm_mech_cipher_state_t;

typedef union hhsm_mech_drbg_ctx
{
    hctr_drbg_context_t ctr;
    hhash_drbg_context_t hash;
    hhmac_drbg_context_t hmac;
} hhsm_mech_drbg_ctx_t;

typedef struct hhsm_mech_context
{
    uint32_t magic;
    hhsm_mechanism_t mechanism;
    hhsm_operation_kind_t kind;
    uint32_t flags;
    hhsm_services_t services;
    hhsm_mechanism_params_t params;
    uint8_t *owned[HHSM_MECH_MAX_OWNED_BUFFERS];
    size_t owned_lengths[HHSM_MECH_MAX_OWNED_BUFFERS];
    size_t owned_count;
    uint8_t *key;
    size_t key_length;
    uint8_t *input;
    size_t input_length;
    size_t input_capacity;
    size_t output_length;
    bool has_input;
    bool started;
    bool finalized;
    bool failed;
    hhsm_error_t error;
    union
    {
        hhsm_mech_hash_state_t hash;
        hhsm_mech_mac_state_t mac;
        hhsm_mech_cipher_state_t cipher;
        hhsm_mech_drbg_ctx_t drbg;
    } state;
} hhsm_mech_context_t;

typedef struct hhsm_provider_mech_op
{
    bool in_use;
    bool busy;
    void *session_usr;
    hhsm_session_id_t session_id;
    hhsm_mech_context_t context;
} hhsm_provider_mech_op_t;

typedef struct hhsm_provider_hpke_op
{
    bool in_use;
    bool busy;
    bool sender;
    void *session_usr;
    hhsm_session_id_t session_id;
    hhpke_context_ex_t context;
} hhsm_provider_hpke_op_t;

/* 机制元数据与策略。 */
bool hhsm_mech_lookup_info(hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info);
bool hhsm_mech_policy_allows(hhsm_mechanism_t mechanism,uint32_t policy_flags);
bool hhsm_mech_hash_policy_allows(hhsm_hash_algorithm_t hash,uint32_t policy_flags);
bool hhsm_mech_params_policy_allows(const hhsm_mechanism_params_t *params,uint32_t policy_flags);
bool hhsm_mech_requires_key(hhsm_mechanism_t mechanism);
bool hhsm_mech_is_supported_kind(hhsm_mechanism_t mechanism,hhsm_operation_kind_t kind);
hhsm_error_t hhsm_mech_validate_params(const hhsm_mechanism_params_t *params);
bool hhsm_mech_mechanism_known(hhsm_mechanism_t mechanism);

/* 密钥生成/校验/公钥导出。 */
hhsm_error_t hhsm_mech_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_validate_key(const hhsm_object_record_t *record);
hhsm_error_t hhsm_mech_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services);

/* 共享操作引擎。 */
hhsm_error_t hhsm_mech_context_init(hhsm_mech_context_t *ctx,const hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_context_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_context_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *output_length);
void hhsm_mech_context_cleanup(hhsm_mech_context_t *ctx);
hhsm_error_t hhsm_mech_execute_once(const hhsm_object_record_t *record,const hhsm_object_operation_request_t *request,
        const hhsm_services_t *services);

/* 对称/摘要/MAC/KDF/RNG引擎入口。 */
hhsm_error_t hhsm_mech_sym_init(hhsm_mech_context_t *ctx);
hhsm_error_t hhsm_mech_sym_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_sym_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *output_length);
bool hhsm_mech_sym_handles(hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_mech_sym_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_sym_validate_key(const hhsm_object_record_t *record);

/* 传统非对称引擎入口。 */
hhsm_error_t hhsm_mech_asym_init(hhsm_mech_context_t *ctx);
hhsm_error_t hhsm_mech_asym_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_asym_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *output_length);
bool hhsm_mech_asym_handles(hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_mech_asym_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_asym_validate_key(const hhsm_object_record_t *record);
hhsm_error_t hhsm_mech_asym_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services);

/* 密钥协商/KEM/HPKE引擎入口。 */
hhsm_error_t hhsm_mech_agree_init(hhsm_mech_context_t *ctx);
hhsm_error_t hhsm_mech_agree_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_agree_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *output_length);
bool hhsm_mech_agree_handles(hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_mech_agree_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_agree_validate_key(const hhsm_object_record_t *record);
hhsm_error_t hhsm_mech_agree_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services);

/* HPKE共享引擎：参数转换、密钥提取与上下文操作。 */
void hhsm_mech_hpke_params_from_public(hhsm_mechanism_params_t *out,const hhsm_hpke_params_t *params);
hhsm_error_t hhsm_mech_hpke_extract_key(const hhsm_object_record_t *record,bool need_private,
        uint32_t kem_id,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_hpke_sender_setup(hhpke_context_ex_t *ctx,const hhsm_object_record_t *recipient,
        const hhsm_object_record_t *sender,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length);
hhsm_error_t hhsm_mech_hpke_receiver_setup(hhpke_context_ex_t *ctx,const hhsm_object_record_t *recipient,
        const hhsm_object_record_t *sender,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length);
hhsm_error_t hhsm_mech_hpke_seal(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,
        const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length);
hhsm_error_t hhsm_mech_hpke_open(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length);
hhsm_error_t hhsm_mech_hpke_export(const hhpke_context_ex_t *ctx,
        const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);

/* 后量子KEM/签名引擎入口。 */
hhsm_error_t hhsm_mech_pq_init(hhsm_mech_context_t *ctx);
hhsm_error_t hhsm_mech_pq_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_pq_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *output_length);
bool hhsm_mech_pq_handles(hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_mech_pq_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_pq_validate_key(const hhsm_object_record_t *record);
hhsm_error_t hhsm_mech_pq_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_pq_prepare_import(hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        const uint8_t *material,size_t material_length,const hhsm_mechanism_params_t *params,
        uint8_t *output,size_t output_capacity,size_t *output_length);

/* 有状态签名引擎与原子状态辅助。 */
typedef struct hhsm_stateful_key_info
{
    hhsm_mechanism_t mechanism;
    uint32_t variant;
    const uint8_t *params_blob;
    size_t params_blob_length;
    const uint8_t *private_key;
    size_t private_key_length;
    const uint8_t *public_key;
    size_t public_key_length;
    uint32_t leaf_index;
    uint32_t max_leaves;
    size_t signature_size;
} hhsm_stateful_key_info_t;

bool hhsm_mech_stateful_handles(hhsm_mechanism_t mechanism);
bool hhsm_mech_is_stateful(hhsm_mechanism_t mechanism);
bool hhsm_mech_is_post_quantum(hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_mech_stateful_init(hhsm_mech_context_t *ctx);
hhsm_error_t hhsm_mech_stateful_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_stateful_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_stateful_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_stateful_validate_key(const hhsm_object_record_t *record);
hhsm_error_t hhsm_mech_stateful_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services);
hhsm_error_t hhsm_mech_stateful_prepare_import(hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        const uint8_t *material,size_t material_length,const hhsm_mechanism_params_t *params,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_mech_stateful_check_state(const hhsm_object_record_t *record,
        uint64_t object_id,uint64_t state_generation,const uint8_t *state_data,size_t state_length,
        hhsm_stateful_signature_info_t *info);
hhsm_error_t hhsm_mech_stateful_sign_core(const hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const uint8_t *message,size_t message_length,
        uint64_t state_generation,const uint8_t *state_data,size_t state_length,
        uint8_t *signature,size_t signature_capacity,size_t *signature_length,
        uint8_t *new_state,size_t new_state_capacity,size_t *new_state_length);

/* 由非对称密钥辅助导出的内部接口(供协商与HPKE复用)。 */
typedef struct hhsm_asym_field
{
    uint8_t tag;
    const uint8_t *data;
    size_t length;
} hhsm_asym_field_t;
typedef struct hhsm_asym_blob
{
    uint8_t kind;
    uint16_t algorithm;
    hhsm_asym_field_t fields[12];
    size_t field_count;
} hhsm_asym_blob_t;
#define HHSM_ASYM_KIND_PUBLIC       (1U)
#define HHSM_ASYM_KIND_PRIVATE      (2U)
void hhsm_asym_put_u32_le(uint8_t *out,uint32_t value);
uint32_t hhsm_asym_get_u32_le(const uint8_t *in);
size_t hhsm_asym_blob_size(const hhsm_asym_field_t *fields,size_t count);
bool hhsm_asym_blob_build(uint8_t kind,uint16_t algorithm,const hhsm_asym_field_t *fields,size_t count,
        uint8_t *output,size_t capacity,size_t *output_length);
bool hhsm_asym_blob_parse(const uint8_t *data,size_t length,hhsm_asym_blob_t *blob);
const hhsm_asym_field_t *hhsm_asym_field_find(const hhsm_asym_blob_t *blob,uint8_t tag);
bool hhsm_asym_is_blob(const uint8_t *data,size_t length);
void hhsm_asym_normalize_field(const uint8_t **data,size_t *length);
hhsm_curve_t hhsm_asym_curve_from_key_blob(const hhsm_asym_blob_t *blob);
size_t hhsm_ec_curve_bytes(hhsm_curve_t curve);
const void *hhsm_ec_bin_curve_raw(hhsm_curve_t curve);
bool hhsm_ec_prime_keygen(hhsm_curve_t curve,uint8_t *pub,size_t pub_cap,size_t *pub_len,
        uint8_t *priv,size_t priv_cap,size_t *priv_len);
bool hhsm_ec_prime_pub_from_priv(hhsm_curve_t curve,uint8_t *pub,size_t pub_cap,size_t *pub_len,
        const uint8_t *priv,size_t priv_len);
bool hhsm_ec_agree(hhsm_curve_t curve,const uint8_t *priv,size_t priv_len,
        const uint8_t *peer_pub,size_t peer_pub_len,uint8_t *shared,size_t shared_cap,size_t *shared_len);
bool hhsm_ec_uncompress_public(hhsm_curve_t curve,const uint8_t *pub,size_t pub_len,
        uint8_t *output,size_t output_capacity,size_t *output_length);
bool hhsm_gost_curve_from_enum(hhsm_curve_t curve,const hgost_curve_t **out);
hgost_curve_id_t hhsm_gost_curve_id(hhsm_curve_t curve);

/* 对象包装扩展/派生共享实现。 */
#define HHSM_OBJECT_WRAP_EX_MAGIC "HHSMKW02"
#define HHSM_OBJECT_WRAP_EX_PLAINTEXT_MAX HHSM_OBJECT_WRAP_PLAINTEXT_MAX
hhsm_error_t hhsm_object_wrap_record_ex(const hhsm_object_record_t *wrapping_key,
        const hhsm_object_record_t *target,const hhsm_mechanism_params_t *params,
        uint8_t *output,size_t output_capacity,size_t *output_length,
        const hhsm_services_t *services,uint32_t policy_flags);
hhsm_error_t hhsm_object_unwrap_record_ex(const hhsm_object_record_t *wrapping_key,
        const uint8_t *wrapped,size_t wrapped_length,const hhsm_mechanism_params_t *params,
        hhsm_object_record_t *out_record,const hhsm_services_t *services,uint32_t policy_flags);
hhsm_error_t hhsm_object_prepare_unwrapped_record(hhsm_object_record_t *unwrapped,
        const hhsm_object_template_t *params,uint64_t now_ms);
hhsm_error_t hhsm_mech_derive_to_record(const hhsm_object_record_t *base_key,
        const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        hhsm_object_record_t *out_record,uint64_t now_ms,
        const hhsm_services_t *services);

/* 通用小工具。 */
void *hhsm_mech_alloc(const hhsm_services_t *services,size_t size);
void hhsm_mech_free(const hhsm_services_t *services,void *ptr,size_t size);
bool hhsm_mech_buffer_append(hhsm_mech_context_t *ctx,const uint8_t *data,size_t length,size_t limit);
hhsm_error_t hhsm_mech_param_copy(hhsm_mech_context_t *ctx,const hhsm_mechanism_params_t *params);
bool hhsm_mech_get_nonce(const hhsm_mechanism_params_t *params,const uint8_t **data,size_t *length);
hhsm_error_t hhsm_mech_map_hash(hhsm_hash_algorithm_t hash,hhkdf_hash_t *out);
int hhsm_mech_hash_oneshot(hhsm_hash_algorithm_t alg,const uint8_t *input,size_t length,uint8_t *output,size_t capacity,size_t *outlen);

size_t hhsm_mech_known_count(void);
bool hhsm_mech_known_at(size_t index,hhsm_mechanism_t *mechanism);

#endif // __HHSM_MECHANISM_INTERNAL_H__
