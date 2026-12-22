/***************************************************************
 * Name:      hpkcs7_internal.h
 * Purpose:   声明hpkcs7内部解析与编码辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPKCS7_INTERNAL_H__
#define __HPKCS7_INTERNAL_H__

#include "../hpkcs7.h"
#include "../../hdefaults.h"
#include "../hsecurezero.h"
#include "../hpbkdf2.h"
#include "../hmlkem.h"

#define HPKCS7_SPKI_KEY_BYTES ((HMLKEM1024_PUBLIC_KEY_BYTES > 1024u) ? HMLKEM1024_PUBLIC_KEY_BYTES : 1024u)
#include "string.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct
{
    hpkcs7_limits_t limits;
    size_t elements;
}   hpkcs7_parse_state_t;

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t offset;
    hpkcs7_parse_state_t *state;
    size_t depth;
}   hpkcs7_cursor_t;

static void hpkcs7_state_init(hpkcs7_parse_state_t *state,const hpkcs7_limits_t *limits);

static hpkcs7_status_t hpkcs7_read_der_shallow(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed);
static hpkcs7_status_t hpkcs7_validate_der_children(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth);
static hpkcs7_status_t hpkcs7_validate_der_prefix(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed);
static hpkcs7_status_t hpkcs7_validate_ber_one(hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth,hpkcs7_tlv_t *tlv,size_t *consumed);

static void hpkcs7_cursor_init(hpkcs7_cursor_t *cursor,hpkcs7_parse_state_t *state,const uint8_t *data,size_t length,size_t depth);
static bool hpkcs7_cursor_has_more(const hpkcs7_cursor_t *cursor);
static hpkcs7_status_t hpkcs7_cursor_next(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv);

static hpkcs7_status_t hpkcs7_read_sequence(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv);
static hpkcs7_status_t hpkcs7_read_oid(hpkcs7_cursor_t *cursor,const hpkcs7_parse_state_t *state,hpkcs7_tlv_t *tlv);
static hpkcs7_status_t hpkcs7_read_integer_tlv(hpkcs7_cursor_t *cursor,hpkcs7_tlv_t *tlv);
static hpkcs7_status_t hpkcs7_integer_tlv_to_u32(const hpkcs7_tlv_t *tlv,uint32_t *value);

static hpkcs7_status_t hpkcs7_oid_validate_content(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits);
static hpkcs7_status_t hpkcs7_validate_der_blob(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits);

static size_t hpkcs7_der_header_size(size_t content_length);
static size_t hpkcs7_der_write_header(uint8_t tag,size_t content_length,uint8_t *output);
static bool hpkcs7_size_add(size_t a,size_t b,size_t *result);
static bool hpkcs7_size_mul(size_t a,size_t b,size_t *result);
static int hpkcs7_der_compare(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length);
static hpkcs7_status_t hpkcs7_der_encode_wrap(uint8_t tag,const uint8_t *content,size_t content_length,uint8_t *output,size_t output_capacity,size_t *output_length);
static hpkcs7_status_t hpkcs7_alloc_copy(const uint8_t *data,size_t length,uint8_t **output);
static void hpkcs7_free_buffer(uint8_t **data,size_t *length);

static hpkcs7_status_t hpkcs7_encode_attribute_internal(const hpkcs7_attribute_t *attribute,const hpkcs7_limits_t *limits,uint8_t **output,size_t *output_length);
static hpkcs7_status_t hpkcs7_parse_attribute_internal(hpkcs7_parse_state_t *state,const hpkcs7_tlv_t *tlv,size_t depth,const hpkcs7_limits_t *limits,hpkcs7_attribute_t *attribute);

typedef struct
{
    uint8_t *data;
    size_t length;
    size_t capacity;
}   hpkcs7_buffer_t;

static void hpkcs7_buffer_init(hpkcs7_buffer_t *buffer);
static void hpkcs7_buffer_free(hpkcs7_buffer_t *buffer);
static hpkcs7_status_t hpkcs7_buffer_append(hpkcs7_buffer_t *buffer,const uint8_t *data,size_t length);
static hpkcs7_status_t hpkcs7_buffer_append_tlv(hpkcs7_buffer_t *buffer,uint8_t tag,const uint8_t *content,size_t content_length);
static hpkcs7_status_t hpkcs7_buffer_append_integer(hpkcs7_buffer_t *buffer,uint32_t value);
static hpkcs7_status_t hpkcs7_buffer_append_oid(hpkcs7_buffer_t *buffer,const uint8_t *oid,size_t oid_length);

typedef struct
{
    const uint8_t *issuer;
    size_t issuer_length;
    const uint8_t *serial_number;
    size_t serial_number_length;
    const uint8_t *subject_public_key_info;
    size_t subject_public_key_info_length;
    const uint8_t *subject_key_identifier;
    size_t subject_key_identifier_length;
    bool has_subject_key_identifier;
}   hpkcs7_certificate_info_t;

static hpkcs7_status_t hpkcs7_internal_parse_certificate(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_certificate_info_t *info);
static uint32_t hpkcs7_signed_data_required_version(const hpkcs7_signed_data_t *signed_data);

static const uint8_t *hpkcs7_internal_oid_content_type_attribute(size_t *length);
static const uint8_t *hpkcs7_internal_oid_message_digest_attribute(size_t *length);
static const uint8_t *hpkcs7_internal_oid_signing_time_attribute(size_t *length);
static const uint8_t *hpkcs7_internal_oid_signed_data(size_t *length);

static const uint8_t *hpkcs7_internal_digest_oid(hx509_digest_algorithm_t digest,size_t *length);
static bool hpkcs7_internal_digest_from_oid(const uint8_t *oid,size_t length,hx509_digest_algorithm_t *digest);
static size_t hpkcs7_internal_digest_length(hx509_digest_algorithm_t digest);
static bool hpkcs7_internal_digest_is_weak(hx509_digest_algorithm_t digest);
static hpkcs7_status_t hpkcs7_internal_digest_compute(hx509_digest_algorithm_t digest,const uint8_t *data,size_t length,uint8_t *output,size_t *output_length);

static hpkcs7_status_t hpkcs7_internal_validate_digest_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hx509_digest_algorithm_t *digest);
static hpkcs7_status_t hpkcs7_internal_validate_signature_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hx509_signature_algorithm_t *signature_algorithm,hx509_pss_parameters_t *pss,bool *is_pss,bool *is_generic_rsa);
static bool hpkcs7_internal_signature_required_digest(hx509_signature_algorithm_t algorithm,hx509_digest_algorithm_t *digest);
static bool hpkcs7_internal_rsa_combined_algorithm(hx509_digest_algorithm_t digest,hx509_signature_algorithm_t *algorithm);
static const uint8_t *hpkcs7_internal_signature_oid(hx509_signature_algorithm_t algorithm,size_t *length);
static hpkcs7_status_t hpkcs7_internal_build_signature_algorithm(hx509_signature_algorithm_t algorithm,const hx509_pss_parameters_t *pss,hpkcs7_algorithm_identifier_t *algorithm_identifier,const hpkcs7_limits_t *limits);

static hpkcs7_status_t hpkcs7_internal_validate_signed_attributes(const hpkcs7_attributes_t *attributes,const hpkcs7_oid_t *content_type,hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits);
static hpkcs7_status_t hpkcs7_internal_validate_unsigned_attributes(const hpkcs7_attributes_t *attributes,const hpkcs7_limits_t *limits);
static hpkcs7_status_t hpkcs7_internal_encode_attributes_der(const hpkcs7_attributes_t *attributes,uint8_t tag,hpkcs7_buffer_t *output,const hpkcs7_limits_t *limits);
static hpkcs7_status_t hpkcs7_internal_encode_time(int64_t unix_time,uint8_t *output,size_t output_capacity,size_t *output_length);
static bool hpkcs7_internal_time_tlv_valid(const hpkcs7_tlv_t *tlv);

/* EnvelopedData内部辅助 */
typedef struct
{
    hpkcs7_content_cipher_t cipher;
    size_t key_length;
    size_t iv_length;
    size_t tag_length;
    bool aead;
    uint8_t iv[HPKCS7_MAX_IV_LENGTH];
} hpkcs7_content_cipher_params_t;

static hpkcs7_status_t hpkcs7_internal_resolve_content_cipher(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_content_cipher_params_t *params);
static hpkcs7_status_t hpkcs7_internal_build_content_cipher_algorithm(hpkcs7_content_cipher_t cipher,const uint8_t *iv,size_t iv_length,uint8_t tag_length,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);
static size_t hpkcs7_internal_content_cipher_key_length(hpkcs7_content_cipher_t cipher);
static bool hpkcs7_internal_content_cipher_is_aead(hpkcs7_content_cipher_t cipher);

typedef struct
{
    hx509_digest_algorithm_t hash;
    hx509_digest_algorithm_t mgf_hash;
    uint8_t *label;
    size_t label_length;
} hpkcs7_oaep_params_t;

static void hpkcs7_internal_oaep_params_init(hpkcs7_oaep_params_t *params);
static void hpkcs7_internal_oaep_params_free(hpkcs7_oaep_params_t *params);
static hpkcs7_status_t hpkcs7_internal_parse_oaep_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_oaep_params_t *params);
static hpkcs7_status_t hpkcs7_internal_build_oaep_algorithm(hx509_digest_algorithm_t hash,hx509_digest_algorithm_t mgf_hash,const uint8_t *label,size_t label_length,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);

typedef struct
{
    hpkcs7_key_wrap_algorithm_t algorithm;
    size_t key_length;
} hpkcs7_key_wrap_info_t;

static hpkcs7_status_t hpkcs7_internal_resolve_key_wrap_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_key_wrap_info_t *info);
static hpkcs7_status_t hpkcs7_internal_build_key_wrap_algorithm(hpkcs7_key_wrap_algorithm_t wrap,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);

typedef struct
{
    bool is_ecdh;
    bool is_hkdf;
    bool is_dh;
    bool is_gost;
    bool gost_512;
    bool is_kem;
    bool is_hpke;
    uint16_t hpke_kem_id;
    uint16_t hpke_kdf_id;
    uint16_t hpke_aead_id;
    hx509_digest_algorithm_t hash;
    hpkcs7_key_wrap_info_t wrap;
} hpkcs7_key_agreement_scheme_t;

static hpkcs7_status_t hpkcs7_internal_resolve_key_agreement_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_key_agreement_scheme_t *scheme);
static hpkcs7_status_t hpkcs7_internal_build_key_agreement_algorithm(const hpkcs7_key_agreement_scheme_t *scheme,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);

typedef struct
{
    uint8_t *salt;
    size_t salt_length;
    uint32_t iterations;
    uint32_t key_length;
    bool has_key_length;
    hpbkdf2_hash_t prf;
} hpkcs7_pbkdf2_params_t;

static void hpkcs7_internal_pbkdf2_params_init(hpkcs7_pbkdf2_params_t *params);
static void hpkcs7_internal_pbkdf2_params_free(hpkcs7_pbkdf2_params_t *params);
static hpkcs7_status_t hpkcs7_internal_parse_pbkdf2_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_pbkdf2_params_t *params);
static hpkcs7_status_t hpkcs7_internal_build_pbkdf2_algorithm(hpbkdf2_hash_t prf,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint32_t key_length,bool include_key_length,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);
static hpkcs7_status_t hpkcs7_internal_parse_pwri_kek_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *inner);
static hpkcs7_status_t hpkcs7_internal_build_pwri_kek_algorithm(const hpkcs7_algorithm_identifier_t *inner,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);

typedef enum
{
    HPKCS7_KEM_ALGORITHM_NONE = 0,
    HPKCS7_KEM_ALGORITHM_ML_KEM_512,
    HPKCS7_KEM_ALGORITHM_ML_KEM_768,
    HPKCS7_KEM_ALGORITHM_ML_KEM_1024
} hpkcs7_kem_algorithm_t;

static hpkcs7_status_t hpkcs7_internal_resolve_kem_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hpkcs7_kem_algorithm_t *kem);
static hpkcs7_status_t hpkcs7_internal_build_kem_algorithm(hpkcs7_kem_algorithm_t kem,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);
static hpkcs7_status_t hpkcs7_internal_resolve_kem_kdf(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits,hx509_digest_algorithm_t *digest);
static hpkcs7_status_t hpkcs7_internal_build_kem_kdf(hx509_digest_algorithm_t digest,const hpkcs7_limits_t *limits,hpkcs7_algorithm_identifier_t *algorithm);

static hpkcs7_status_t hpkcs7_internal_validate_key_encryption_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits);
static hpkcs7_status_t hpkcs7_internal_validate_key_derivation_algorithm(const hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPKCS7_INTERNAL_H__
