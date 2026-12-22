/***************************************************************
 * Name:      hhsm_pkcs11_internal.h
 * Purpose:   声明hhsm可选PKCS#11适配层内部结构与共享辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_PKCS11_INTERNAL_H__
#define __HHSM_PKCS11_INTERNAL_H__
#include "hhsm_internal.h"
#include "hhsm_object_internal.h"
#include "hhsm_mechanism_internal.h"
#include "hhsm_pkcs11.h"

#if HHSM_PKCS11_ENABLE

#define HHSM_PKCS11_MAGIC               (0x48504B31UL) /* "HPK1" */
#define HHSM_PKCS11_TEMPLATE_MAX_ATTRS  (40U)
#define HHSM_PKCS11_TEMPLATE_BYTES      (768U)

typedef struct hhsm_pkcs11_object
{
    bool in_use;
    bool token_object;
    uint64_t handle;
    uint32_t handle_generation;
    uint32_t handle_refs;
    hhsm_object_id_t object_id;
    hhsm_slot_id_t slot_id;
    CK_OBJECT_HANDLE ck_handle;
    CK_OBJECT_HANDLE ck_public_handle;  /* 生成密钥对时关联公钥对象句柄 */
    CK_OBJECT_HANDLE ck_handles[HHSM_PKCS11_MAX_SESSIONS];
    CK_OBJECT_HANDLE ck_public_handles[HHSM_PKCS11_MAX_SESSIONS];
    uint8_t cached_public_point[68];    /* 导入EC私钥时缓存的压缩公钥点 */
    uint32_t cached_public_point_length;
    hhsm_object_class_t object_class;
    uint32_t flags;
    uint32_t usage;
    hhsm_mechanism_t algorithm;
    uint32_t allowed_mechanism_count;
    hhsm_mechanism_t allowed_mechanisms[HHSM_OBJECT_MAX_MECHANISMS];
    uint32_t id_length;
    uint8_t id[HHSM_OBJECT_ID_MAX];
    char label[HHSM_OBJECT_LABEL_MAX];
    uint32_t generation;
    uint32_t material_length;
    uint64_t created_ms;
    uint64_t modified_ms;
} hhsm_pkcs11_object_t;

typedef struct hhsm_pkcs11_session
{
    bool in_use;
    hhsm_session_id_t session_id;
    CK_SESSION_HANDLE ck_session;
    hhsm_slot_id_t slot_id;
    hhsm_token_id_t token_id;
    hhsm_role_t role;
    hhsm_session_state_t state;
    uint32_t flags;
    uint64_t last_activity_ms;
} hhsm_pkcs11_session_t;

typedef enum hhsm_pkcs11_op_mode
{
    HHSM_PKCS11_OP_NONE = 0,
    HHSM_PKCS11_OP_DIGEST,
    HHSM_PKCS11_OP_MAC_SIGN,
    HHSM_PKCS11_OP_MAC_VERIFY,
    HHSM_PKCS11_OP_SIGN,
    HHSM_PKCS11_OP_VERIFY,
    HHSM_PKCS11_OP_CIPHER_STREAM,
    HHSM_PKCS11_OP_AEAD_BUFFER,
    HHSM_PKCS11_OP_RANDOM
} hhsm_pkcs11_op_mode_t;

typedef struct hhsm_pkcs11_op
{
    bool in_use;
    bool busy;
    void *session_usr;
    hhsm_session_id_t session_id;
    hhsm_mechanism_t mechanism;
    hhsm_operation_kind_t kind;
    hhsm_pkcs11_op_mode_t mode;
    CK_SESSION_HANDLE ck_session;
    CK_OBJECT_HANDLE ck_key;
    bool has_key;
    hhsm_pkcs11_object_t key_object;
    bool decrypt;
    bool aead;
    bool has_tag_out;
    uint8_t *tag_out;
    size_t tag_out_capacity;
    size_t *tag_out_length;
    uint8_t *tag;
    size_t tag_length;
    uint8_t *nonce;
    size_t nonce_length;
    uint8_t *iv;
    size_t iv_length;
    uint8_t *aad;
    size_t aad_length;
    uint8_t *label;
    size_t label_length;
    uint8_t *context;
    size_t context_length;
    hhsm_mechanism_params_t saved_params;
    uint8_t *input;
    size_t input_length;
    size_t input_capacity;
} hhsm_pkcs11_op_t;

typedef struct hhsm_pkcs11_state
{
    uint32_t magic;
    hhsm_services_t services;
    hhsm_pkcs11_config_t config;
    const CK_FUNCTION_LIST *fn;
    void *module_handle;
    bool module_dynamic;
    bool initialized;
    bool initialized_by_us;
    uint32_t max_sessions;
    uint64_t session_timeout_ms;
    uint32_t mechanism_policy;
    CK_SLOT_ID slots[HHSM_PKCS11_MAX_SLOTS];
    uint32_t slot_count;
    CK_INFO ck_info;
    hhsm_pkcs11_session_t sessions[HHSM_PKCS11_MAX_SESSIONS];
    hhsm_pkcs11_object_t objects[HHSM_PKCS11_MAX_OBJECTS];
    hhsm_pkcs11_op_t ops[HHSM_PKCS11_MAX_MECHANISM_OPERATIONS];
    uint64_t next_session_id;
    uint64_t next_object_id;
    uint32_t next_handle_generation;
    bool has_extension;
    hhsm_pkcs11_extension_t extension;
    hhsm_pkcs11_mechanism_map_t mechanism_maps[HHSM_PKCS11_MAX_MECHANISM_MAPS];
    uint32_t mechanism_map_count;
} hhsm_pkcs11_state_t;

#define HHSM_PKCS11_MECH_BINDING_FLAG_SIGN        (1U << 0)
#define HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN      (1U << 1)
#define HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET   (1U << 2)
#define HHSM_PKCS11_MECH_BINDING_FLAG_KEM         (1U << 3)
#define HHSM_PKCS11_MECH_BINDING_FLAG_HPKE        (1U << 4)
#define HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL    (1U << 5)

typedef struct hhsm_pkcs11_mech_binding
{
    hhsm_mechanism_t mechanism;
    CK_MECHANISM_TYPE operation_mechanism;
    CK_MECHANISM_TYPE keygen_mechanism;
    CK_KEY_TYPE key_type;
    CK_ULONG parameter_set;
    uint32_t flags;
} hhsm_pkcs11_mech_binding_t;

typedef struct hhsm_pkcs11_template
{
    CK_ATTRIBUTE attrs[HHSM_PKCS11_TEMPLATE_MAX_ATTRS];
    size_t count;
    CK_BBOOL bools[16];
    size_t bool_count;
    CK_ULONG ulongs[12];
    size_t ulong_count;
    CK_BYTE bytes[HHSM_PKCS11_TEMPLATE_BYTES];
    size_t byte_count;
} hhsm_pkcs11_template_t;

/* 核心辅助（hhsm_pkcs11.c）。 */
bool hhsm_pkcs11_state_valid(const hhsm_pkcs11_state_t *state);
void hhsm_pkcs11_lock(hhsm_pkcs11_state_t *state);
void hhsm_pkcs11_unlock(hhsm_pkcs11_state_t *state);
uint64_t hhsm_pkcs11_now(const hhsm_pkcs11_state_t *state);
hhsm_error_t hhsm_pkcs11_map_rv(CK_RV rv);
hhsm_error_t hhsm_pkcs11_require_session(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t now,bool require_login,bool require_rw,
        hhsm_pkcs11_session_t *out_session);
hhsm_error_t hhsm_pkcs11_require_login(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t now,hhsm_pkcs11_session_t *out_session);
hhsm_object_id_t hhsm_pkcs11_object_id_from_handle_locked(hhsm_pkcs11_state_t *state,uint64_t handle);
hhsm_error_t hhsm_pkcs11_object_lookup_locked(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_pkcs11_object_t *out_object);
hhsm_error_t hhsm_pkcs11_object_get(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_pkcs11_object_t *out_object);
hhsm_error_t hhsm_pkcs11_object_get_session(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,CK_SESSION_HANDLE ck_session,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_pkcs11_object_t *out_object);
hhsm_error_t hhsm_pkcs11_object_bind_session(hhsm_pkcs11_state_t *state,uint64_t handle,
        void *session_usr,hhsm_session_id_t session_id,CK_OBJECT_HANDLE ck_handle,
        CK_OBJECT_HANDLE ck_public_handle);
hhsm_error_t hhsm_pkcs11_object_alloc_handle(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        const hhsm_pkcs11_object_t *object,uint64_t *out_handle);
void hhsm_pkcs11_object_attributes(const hhsm_pkcs11_object_t *object,hhsm_object_attributes_t *attributes);
hhsm_error_t hhsm_pkcs11_object_check_usage(const hhsm_pkcs11_object_t *object,
        hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_pkcs11_object_check_plain_export(const hhsm_pkcs11_object_t *object);
hhsm_error_t hhsm_pkcs11_object_check_wrap_export(const hhsm_pkcs11_object_t *object);
hhsm_error_t hhsm_pkcs11_audit(hhsm_pkcs11_state_t *state,uint32_t event_type,hhsm_error_t result,
        hhsm_role_t role,hhsm_slot_id_t slot_id,hhsm_token_id_t token_id,
        hhsm_session_id_t session_id,hhsm_object_id_t object_id,uint64_t now);

/* 模板构造辅助（hhsm_pkcs11.c）。 */
void hhsm_pkcs11_template_init(hhsm_pkcs11_template_t *builder);
bool hhsm_pkcs11_template_add_raw(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,
        const void *value,size_t length);
bool hhsm_pkcs11_template_add_bool(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,bool value);
bool hhsm_pkcs11_template_add_ulong(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,CK_ULONG value);
bool hhsm_pkcs11_template_add_bytes(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,
        const void *value,size_t length);

/* 机制映射辅助（hhsm_pkcs11.c）。 */
bool hhsm_pkcs11_hash_to_ckm(hhsm_hash_algorithm_t hash,CK_MECHANISM_TYPE *out_mech);
bool hhsm_pkcs11_digest_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech);
bool hhsm_pkcs11_hmac_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech);
bool hhsm_pkcs11_mac_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech);
bool hhsm_pkcs11_cipher_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech);
bool hhsm_pkcs11_key_type(hhsm_object_class_t object_class,hhsm_mechanism_t mechanism,CK_KEY_TYPE *out_type);
bool hhsm_pkcs11_key_type_state(const hhsm_pkcs11_state_t *state,hhsm_object_class_t object_class,
        hhsm_mechanism_t mechanism,CK_KEY_TYPE *out_type);
bool hhsm_pkcs11_mechanism_binding(const hhsm_pkcs11_state_t *state,hhsm_mechanism_t mechanism,
        hhsm_pkcs11_mech_binding_t *binding);
bool hhsm_pkcs11_mechanism_parameter_set(const hhsm_pkcs11_state_t *state,hhsm_mechanism_t mechanism,
        const hhsm_mechanism_params_t *params, CK_ULONG *out_parameter_set,
        const hhsm_pkcs11_mech_binding_t *binding);
bool hhsm_pkcs11_mechanism_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech);
hhsm_error_t hhsm_pkcs11_slot_has_mechanism(hhsm_pkcs11_state_t *state,uint32_t slot_index,
        CK_MECHANISM_TYPE ckm,bool *supported);
bool hhsm_pkcs11_supports_mechanism(hhsm_pkcs11_state_t *state,hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_pkcs11_mechanism_info_from_ck(hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info);
bool hhsm_pkcs11_curve_to_oid(hhsm_curve_t curve,CK_BYTE *output,size_t capacity,size_t *output_length);
hhsm_curve_t hhsm_pkcs11_oid_to_curve(const uint8_t *data,size_t length);
bool hhsm_pkcs11_der_wrap_octet_string(const uint8_t *data,size_t length,
        uint8_t *output,size_t capacity,size_t *output_length);
const uint8_t *hhsm_pkcs11_der_unwrap_octet_string(const uint8_t *data,size_t length,size_t *out_length);
bool hhsm_pkcs11_compress_point(hhsm_curve_t curve,const uint8_t *point,size_t point_length,
        uint8_t *output,size_t capacity,size_t *output_length);

/* 机制操作与对象使用（hhsm_pkcs11_mech.c）。 */
hhsm_error_t hhsm_pkcs11_object_use(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request);
hhsm_error_t hhsm_pkcs11_mechanism_operation_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_mechanism_params_t *params,void **out_operation_usr);
hhsm_error_t hhsm_pkcs11_mechanism_operation_update(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_mechanism_operation_final(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_mechanism_operation_abort(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr);
hhsm_error_t hhsm_pkcs11_object_wrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_object_unwrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_object_template_t *params,
        const uint8_t *wrapped,size_t wrapped_length,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
hhsm_error_t hhsm_pkcs11_object_wrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,
        const hhsm_mechanism_params_t *mechanism_params,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_object_unwrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_mechanism_params_t *mechanism_params,
        const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
hhsm_error_t hhsm_pkcs11_object_derive(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t base_handle,const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
hhsm_error_t hhsm_pkcs11_object_export_public_key(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_object_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_object_stateful_sign(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request);
hhsm_error_t hhsm_pkcs11_object_stateful_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_stateful_signature_info_t *info);
hhsm_error_t hhsm_pkcs11_resolve_request(const hhsm_object_operation_request_t *request,
        hhsm_mechanism_params_t *out_params);
bool hhsm_pkcs11_extension_ready(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_token_uninit(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_factory_reset(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_user_pin_unblock(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_async(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_state(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_backup(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_stateful(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_hpke(const hhsm_pkcs11_state_t *state);
bool hhsm_pkcs11_ext_has_kem(const hhsm_pkcs11_state_t *state);

/* 扩展回调适配（hhsm_pkcs11.c / hhsm_pkcs11_mech.c）。 */
hhsm_error_t hhsm_pkcs11_ext_async_submit(void *usr,const hhsm_operation_request_t *request,void **out_operation_usr);
hhsm_error_t hhsm_pkcs11_ext_async_poll(void *usr,void *operation_usr,hhsm_operation_status_t *status);
hhsm_error_t hhsm_pkcs11_ext_async_cancel(void *usr,void *operation_usr);
hhsm_error_t hhsm_pkcs11_ext_async_release(void *usr,void *operation_usr);
hhsm_error_t hhsm_pkcs11_ext_state_open(void *usr,void *session_usr,hhsm_session_id_t session_id,uint64_t object_handle);
hhsm_error_t hhsm_pkcs11_ext_state_read(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint8_t *data,size_t *length,uint64_t *generation);
hhsm_error_t hhsm_pkcs11_ext_state_compare_and_swap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint64_t expected_generation,const uint8_t *data,size_t length,uint64_t *new_generation);
hhsm_error_t hhsm_pkcs11_ext_state_release(void *usr,uint64_t object_handle);
hhsm_error_t hhsm_pkcs11_ext_backup_export(void *usr,hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_ext_backup_restore(void *usr,hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
        const uint8_t *input,size_t input_length);
hhsm_error_t hhsm_pkcs11_ext_hpke_sender_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length,void **out_context);
hhsm_error_t hhsm_pkcs11_ext_hpke_receiver_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length,void **out_context);
hhsm_error_t hhsm_pkcs11_ext_hpke_seal(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length);
hhsm_error_t hhsm_pkcs11_ext_hpke_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length);
hhsm_error_t hhsm_pkcs11_ext_hpke_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_pkcs11_ext_hpke_release(void *usr,void *context);
hhsm_error_t hhsm_pkcs11_ext_vendor_call(void *usr,uint32_t operation,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);

#endif // HHSM_PKCS11_ENABLE

#endif // __HHSM_PKCS11_INTERNAL_H__
