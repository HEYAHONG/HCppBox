/***************************************************************
 * Name:      hhsm_provider.h
 * Purpose:   声明HBox HSM provider与运行时公共接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_PROVIDER_H__
#define __HHSM_PROVIDER_H__
#include "hhsm_types.h"
#include "hhsm_object.h"
#include "hhsm_mechanism.h"
#include "hhsm_store.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * Provider回调接口表（只增不改，新增回调追加在末尾）。
 *
 * 约定：
 *  - abi_version必须等于HHSM_PROVIDER_ABI_VERSION。
 *  - 回调中的usr为注册时传入的provider私有上下文。
 *  - 所有回调由运行时在运行时内部锁之外调用。
 *  - 会话相关回调的session_usr/session_id来自open_session；provider必须校验二者匹配，
 *    不匹配或已关闭时返回HHSM_ERR_SESSION_CLOSED，不得访问新会话。
 *  - 未实现的可选回调置NULL，运行时会返回HHSM_ERR_NOT_SUPPORTED。
 *  - destroy在provider注销/上下文销毁时调用，且不得在内部锁持有时回调用户代码。
 *  - 后续可选PKCS#11/动态provider装载必须通过hdefaults libdl(hdlopen/hdlsym/hdlclose)
 *    或用户传入的接口表完成，provider接口不要求核心库直接调用平台动态库接口。
 */
typedef struct hhsm_provider_ops
{
    uint32_t abi_version;
    uint32_t struct_size;
    hhsm_error_t (*get_info)(void *usr,hhsm_provider_info_t *info);
    hhsm_error_t (*get_slot_list)(void *usr,hhsm_slot_id_t *slots,size_t *count);
    hhsm_error_t (*get_slot_info)(void *usr,hhsm_slot_id_t slot_id,hhsm_slot_info_t *info);
    hhsm_error_t (*get_token_info)(void *usr,hhsm_slot_id_t slot_id,hhsm_token_info_t *info);
    hhsm_error_t (*open_session)(void *usr,const hhsm_session_open_params_t *params,void **out_session_usr,hhsm_session_info_t *info);
    hhsm_error_t (*close_session)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    hhsm_error_t (*get_session_info)(void *usr,void *session_usr,hhsm_session_id_t session_id,hhsm_session_info_t *info);
    hhsm_error_t (*login)(void *usr,void *session_usr,hhsm_session_id_t session_id,hhsm_role_t role,const uint8_t *pin,size_t pin_length);
    hhsm_error_t (*logout)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    hhsm_error_t (*token_init)(void *usr,hhsm_slot_id_t slot_id,const uint8_t *so_pin,size_t so_pin_length,const char *label);
    hhsm_error_t (*token_uninit)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    hhsm_error_t (*token_factory_reset)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    hhsm_error_t (*so_pin_change)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                  const uint8_t *old_pin,size_t old_pin_length,
                                  const uint8_t *new_pin,size_t new_pin_length);
    hhsm_error_t (*user_pin_set)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                 const uint8_t *user_pin,size_t user_pin_length);
    hhsm_error_t (*user_pin_change)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                    const uint8_t *old_pin,size_t old_pin_length,
                                    const uint8_t *new_pin,size_t new_pin_length);
    hhsm_error_t (*user_pin_unblock)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    hhsm_error_t (*has_mechanism)(void *usr,hhsm_mechanism_t mechanism,bool *supported);
    hhsm_error_t (*async_submit)(void *usr,const hhsm_operation_request_t *request,void **out_operation_usr);
    hhsm_error_t (*async_poll)(void *usr,void *operation_usr,hhsm_operation_status_t *status);
    hhsm_error_t (*async_cancel)(void *usr,void *operation_usr);
    hhsm_error_t (*async_release)(void *usr,void *operation_usr);
    void (*destroy)(void *usr);
    /* 对象模型回调（追加字段，旧provider未实现时置NULL）。 */
    hhsm_error_t (*object_create)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                  const hhsm_object_template_t *params,
                                  uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_generate)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                    const hhsm_object_template_t *params,
                                    uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_open)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                hhsm_object_id_t object_id,
                                uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_get_attributes)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                          uint64_t handle,hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_update_attributes)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t handle,const hhsm_object_update_params_t *params,
            hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_find)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                const hhsm_object_find_params_t *filter,
                                hhsm_object_id_t *object_ids,size_t *count);
    hhsm_error_t (*object_release)(void *usr,uint64_t handle);
    hhsm_error_t (*object_destroy)(void *usr,void *session_usr,hhsm_session_id_t session_id,uint64_t handle);
    hhsm_error_t (*object_copy)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                uint64_t handle,const hhsm_object_copy_params_t *params,
                                uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_rotate)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                  uint64_t handle,const hhsm_object_rotate_params_t *params,
                                  hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_export)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                  uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*object_policy_check)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                        uint64_t handle,hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism);
    hhsm_error_t (*object_use)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                               uint64_t handle,const hhsm_object_operation_request_t *request);
    hhsm_error_t (*object_wrap)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                uint64_t wrapping_key_handle,uint64_t target_handle,
                                uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*object_unwrap)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                  uint64_t wrapping_key_handle,const hhsm_object_template_t *params,
                                  const uint8_t *wrapped,size_t wrapped_length,
                                  uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
    /* 原子状态与备份恢复回调。 */
    hhsm_error_t (*state_open)(void *usr,void *session_usr,hhsm_session_id_t session_id,uint64_t object_handle);
    hhsm_error_t (*state_read)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                               uint64_t object_handle,uint8_t *data,size_t *length,uint64_t *generation);
    hhsm_error_t (*state_compare_and_swap)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                           uint64_t object_handle,uint64_t expected_generation,
                                           const uint8_t *data,size_t length,uint64_t *new_generation);
    hhsm_error_t (*state_release)(void *usr,uint64_t object_handle);
    hhsm_error_t (*backup_export)(void *usr,hhsm_slot_id_t slot_id,
                                  const hhsm_backup_params_t *params,
                                  uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*backup_restore)(void *usr,hhsm_slot_id_t slot_id,
                                   const hhsm_backup_params_t *params,
                                   const uint8_t *input,size_t input_length);
    /* 密码机制与公钥导出回调（追加字段，旧provider未实现时置NULL）。 */
    hhsm_error_t (*mechanism_get_info)(void *usr,hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info);
    hhsm_error_t (*object_export_public_key)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*mechanism_operation_open)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t handle,const hhsm_mechanism_params_t *params,void **out_operation_usr);
    hhsm_error_t (*mechanism_operation_update)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            void *operation_usr,const uint8_t *input,size_t input_length,
            uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*mechanism_operation_final)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            void *operation_usr,uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*mechanism_operation_abort)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            void *operation_usr);
    /* 密钥协商/派生/扩展包装与HPKE回调（追加字段，旧provider未实现时置NULL）。 */
    hhsm_error_t (*object_derive)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t base_handle,const hhsm_object_operation_request_t *request,
            const hhsm_object_template_t *derived_template,
            uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*object_wrap_ex)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t wrapping_key_handle,uint64_t target_handle,
            const hhsm_mechanism_params_t *mechanism_params,
            uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*object_unwrap_ex)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t wrapping_key_handle,const hhsm_mechanism_params_t *mechanism_params,
            const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,
            uint64_t *out_handle,hhsm_object_attributes_t *out_attributes);
    hhsm_error_t (*hpke_sender_setup)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t recipient_handle,uint64_t sender_handle,
            const hhsm_hpke_params_t *params,
            uint8_t *enc,size_t enc_capacity,size_t *enc_length,
            void **out_context);
    hhsm_error_t (*hpke_receiver_setup)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t recipient_handle,uint64_t sender_handle,
            const hhsm_hpke_params_t *params,
            const uint8_t *enc,size_t enc_length,
            void **out_context);
    hhsm_error_t (*hpke_seal)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            void *context,const uint8_t *aad,size_t aad_length,
            const uint8_t *plaintext,size_t plaintext_length,
            uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length);
    hhsm_error_t (*hpke_open)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            void *context,const uint8_t *aad,size_t aad_length,
            const uint8_t *ciphertext,size_t ciphertext_length,
            uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length);
    hhsm_error_t (*hpke_export)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            void *context,const uint8_t *exporter_context,size_t exporter_context_length,
            uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*hpke_release)(void *usr,void *context);
    /* 有状态签名回调（追加字段，旧provider未实现时置NULL）。 */
    hhsm_error_t (*object_stateful_sign)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t handle,const hhsm_object_operation_request_t *request);
    hhsm_error_t (*object_stateful_info)(void *usr,void *session_usr,hhsm_session_id_t session_id,
            uint64_t handle,hhsm_stateful_signature_info_t *info);
#if HHSM_PKCS11_ENABLE
    /* PKCS#11适配层厂商扩展操作（追加字段，旧provider未实现时置NULL）。 */
    hhsm_error_t (*vendor_call)(void *usr,uint32_t operation,
                                const uint8_t *input,size_t input_length,
                                uint8_t *output,size_t output_capacity,size_t *output_length);
#endif
    /* 会话级加密备份/恢复回调（追加字段，旧provider未实现时置NULL）。 */
    hhsm_error_t (*session_backup_export)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                          hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
                                          uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*session_backup_restore)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                           hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
                                           const uint8_t *input,size_t input_length);
    /* 后续扩展回调只能追加在此行之后。 */
} hhsm_provider_ops_t;

/* 运行时与上下文。 */
void hhsm_runtime_config_init(hhsm_runtime_config_t *config);
hhsm_error_t hhsm_context_create(const hhsm_runtime_config_t *config,hhsm_context_t **out_context);
void hhsm_context_destroy(hhsm_context_t *context);

void hhsm_provider_ops_init(hhsm_provider_ops_t *ops);
hhsm_error_t hhsm_context_register_provider(hhsm_context_t *context,const char *name,
        const hhsm_provider_ops_t *ops,void *usr,hhsm_provider_t **out_provider);
hhsm_error_t hhsm_context_unregister_provider(hhsm_context_t *context,hhsm_provider_t *provider);
hhsm_error_t hhsm_context_find_provider(hhsm_context_t *context,const char *name,hhsm_provider_t **out_provider);
hhsm_error_t hhsm_context_select_provider(hhsm_context_t *context,const char *name,hhsm_provider_t **out_provider);
hhsm_error_t hhsm_context_get_selected_provider(hhsm_context_t *context,hhsm_provider_t **out_provider);
size_t hhsm_context_get_provider_count(hhsm_context_t *context);
const char *hhsm_provider_get_name(const hhsm_provider_t *provider);

/* Provider/槽位/令牌/能力查询。 */
hhsm_error_t hhsm_provider_get_info(hhsm_provider_t *provider,hhsm_provider_info_t *info);
hhsm_error_t hhsm_provider_get_slot_list(hhsm_provider_t *provider,hhsm_slot_id_t *slots,size_t *count);
hhsm_error_t hhsm_slot_get_info(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,hhsm_slot_info_t *info);
hhsm_error_t hhsm_token_get_info(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,hhsm_token_info_t *info);
hhsm_error_t hhsm_provider_has_mechanism(hhsm_provider_t *provider,hhsm_mechanism_t mechanism,bool *supported);

/* 会话、登录/登出、角色与权限。 */
void hhsm_session_open_params_init(hhsm_session_open_params_t *params);
hhsm_error_t hhsm_session_open(hhsm_provider_t *provider,const hhsm_session_open_params_t *params,hhsm_session_t **out_session);
hhsm_error_t hhsm_session_close(hhsm_session_t *session);
hhsm_error_t hhsm_session_get_info(hhsm_session_t *session,hhsm_session_info_t *info);
hhsm_error_t hhsm_session_login(hhsm_session_t *session,hhsm_role_t role,const uint8_t *pin,size_t pin_length);
hhsm_error_t hhsm_session_logout(hhsm_session_t *session);
hhsm_permission_t hhsm_role_permissions(hhsm_role_t role);
hhsm_error_t hhsm_session_check_permission(hhsm_session_t *session,hhsm_permission_t permissions);
hhsm_error_t hhsm_session_has_permission(hhsm_session_t *session,hhsm_permission_t permissions,bool *allowed);

/* 令牌/PIN管理（权限与会话状态由运行时与provider双重校验）。 */
hhsm_error_t hhsm_token_init(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,
                             const uint8_t *so_pin,size_t so_pin_length,const char *label);
hhsm_error_t hhsm_token_uninit(hhsm_session_t *session);
hhsm_error_t hhsm_token_factory_reset(hhsm_session_t *session);
hhsm_error_t hhsm_so_pin_change(hhsm_session_t *session,
                                const uint8_t *old_pin,size_t old_pin_length,
                                const uint8_t *new_pin,size_t new_pin_length);
hhsm_error_t hhsm_user_pin_set(hhsm_session_t *session,const uint8_t *user_pin,size_t user_pin_length);
hhsm_error_t hhsm_user_pin_change(hhsm_session_t *session,
                                  const uint8_t *old_pin,size_t old_pin_length,
                                  const uint8_t *new_pin,size_t new_pin_length);
hhsm_error_t hhsm_user_pin_unblock(hhsm_session_t *session);

/* 异步操作契约：仅声明HHSM_CAP_ASYNC的provider可接受提交，否则返回HHSM_ERR_NOT_SUPPORTED。 */
void hhsm_operation_request_init(hhsm_operation_request_t *request);
hhsm_error_t hhsm_operation_submit(hhsm_provider_t *provider,const hhsm_operation_request_t *request,hhsm_operation_t **out_operation);
hhsm_error_t hhsm_operation_poll(hhsm_operation_t *operation,hhsm_operation_status_t *status);
hhsm_error_t hhsm_operation_cancel(hhsm_operation_t *operation);
hhsm_error_t hhsm_operation_wait(hhsm_operation_t *operation,uint64_t timeout_ms,hhsm_operation_status_t *status);
hhsm_error_t hhsm_operation_release(hhsm_operation_t *operation);

#if HHSM_PKCS11_ENABLE
/* 厂商扩展操作：无对应能力时返回HHSM_ERR_NOT_SUPPORTED。 */
hhsm_error_t hhsm_provider_vendor_call(hhsm_provider_t *provider,uint32_t operation,
                                       const uint8_t *input,size_t input_length,
                                       uint8_t *output,size_t output_capacity,size_t *output_length);
#endif

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_PROVIDER_H__
