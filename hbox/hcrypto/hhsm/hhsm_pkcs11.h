/***************************************************************
 * Name:      hhsm_pkcs11.h
 * Purpose:   声明可选PKCS#11适配provider接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_PKCS11_H__
#define __HHSM_PKCS11_H__
#include "hhsm_types.h"

#if HHSM_PKCS11_ENABLE
#include "hhsm_pkcs11_abi.h"
#include "hhsm_provider.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HHSM_PKCS11_ABI_VERSION             (1U)
#define HHSM_PKCS11_EXTENSION_ABI_VERSION   (HHSM_PKCS11_ABI_VERSION)
#define HHSM_PKCS11_FLAG_NONE               (0U)
#define HHSM_PKCS11_FLAG_INIT_OS_LOCKING    (1U << 0)
#define HHSM_PKCS11_FLAG_MASK               (HHSM_PKCS11_FLAG_INIT_OS_LOCKING)

/*
 * 机制映射条目：为适配层尚未内建标准映射的机制（或需要覆盖为模块私有CKM的
 * 机制）指定密钥生成/操作机制、密钥类型与可选参数集。映射仍必须通过模块
 * C_GetMechanismList能力探测，未声明的机制不会被执行。
 */
typedef struct hhsm_pkcs11_mechanism_map
{
    uint32_t struct_size;
    uint32_t flags;
    hhsm_mechanism_t mechanism;
    CK_MECHANISM_TYPE keygen_mechanism;
    CK_MECHANISM_TYPE operation_mechanism;
    CK_KEY_TYPE key_type;
    CK_ULONG parameter_set;
} hhsm_pkcs11_mechanism_map_t;

/*
 * 可选扩展回调表。用于模块标准接口未覆盖或不完整的能力：
 * 令牌注销/工厂重置/用户PIN解锁、异步轮询、原子状态、备份恢复、
 * 有状态签名、HPKE/KEM封装解封装与厂商扩展操作。
 * 所有回调在适配层内部锁之外调用；session_usr对回调不透明，仅用于回传
 * 会话标识。回调返回非HHSM_OK时适配层失败关闭并清理输出。
 */
typedef struct hhsm_pkcs11_extension
{
    uint32_t abi_version;
    uint32_t struct_size;
    void *usr;
    /* 令牌管理与PIN扩展。 */
    hhsm_error_t (*token_uninit)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    hhsm_error_t (*token_factory_reset)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    hhsm_error_t (*user_pin_unblock)(void *usr,void *session_usr,hhsm_session_id_t session_id);
    /* 异步提交/轮询/取消/释放。 */
    hhsm_error_t (*async_submit)(void *usr,const hhsm_operation_request_t *request,void **out_operation_usr);
    hhsm_error_t (*async_poll)(void *usr,void *operation_usr,hhsm_operation_status_t *status);
    hhsm_error_t (*async_cancel)(void *usr,void *operation_usr);
    hhsm_error_t (*async_release)(void *usr,void *operation_usr);
    /* 原子状态open/read/CAS/release。 */
    hhsm_error_t (*state_open)(void *usr,void *session_usr,hhsm_session_id_t session_id,uint64_t object_handle);
    hhsm_error_t (*state_read)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                               uint64_t object_handle,uint8_t *data,size_t *length,uint64_t *generation);
    hhsm_error_t (*state_compare_and_swap)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                           uint64_t object_handle,uint64_t expected_generation,
                                           const uint8_t *data,size_t length,uint64_t *new_generation);
    hhsm_error_t (*state_release)(void *usr,uint64_t object_handle);
    /* 备份恢复。 */
    hhsm_error_t (*backup_export)(void *usr,hhsm_slot_id_t slot_id,
                                  const hhsm_backup_params_t *params,
                                  uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*backup_restore)(void *usr,hhsm_slot_id_t slot_id,
                                   const hhsm_backup_params_t *params,
                                   const uint8_t *input,size_t input_length);
    /* 有状态签名与状态查询。 */
    hhsm_error_t (*stateful_sign)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                  uint64_t object_handle,const hhsm_object_operation_request_t *request);
    hhsm_error_t (*stateful_info)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                  uint64_t object_handle,hhsm_stateful_signature_info_t *info);
    /* HPKE上下文操作。 */
    hhsm_error_t (*hpke_sender_setup)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                      uint64_t recipient_handle,uint64_t sender_handle,
                                      const hhsm_hpke_params_t *params,
                                      uint8_t *enc,size_t enc_capacity,size_t *enc_length,
                                      void **out_context);
    hhsm_error_t (*hpke_receiver_setup)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                        uint64_t recipient_handle,uint64_t sender_handle,
                                        const hhsm_hpke_params_t *params,
                                        const uint8_t *enc,size_t enc_length,void **out_context);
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
    /* KEM封装/解封装（shared_secret由回调按策略写入调用方缓冲）。 */
    hhsm_error_t (*kem_encapsulate)(void *usr,uint64_t key_handle,
                                    const hhsm_mechanism_params_t *params,
                                    uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length,
                                    uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length);
    hhsm_error_t (*kem_decapsulate)(void *usr,uint64_t key_handle,
                                    const hhsm_mechanism_params_t *params,
                                    const uint8_t *ciphertext,size_t ciphertext_length,
                                    uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length);
    /* 厂商扩展操作。 */
    hhsm_error_t (*vendor_call)(void *usr,uint32_t operation,
                                const uint8_t *input,size_t input_length,
                                uint8_t *output,size_t output_capacity,size_t *output_length);
    /* 会话级备份恢复（追加字段；适配层已校验SO读写会话）。 */
    hhsm_error_t (*session_backup_export)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                          hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
                                          uint8_t *output,size_t output_capacity,size_t *output_length);
    hhsm_error_t (*session_backup_restore)(void *usr,void *session_usr,hhsm_session_id_t session_id,
                                           hhsm_slot_id_t slot_id,const hhsm_backup_params_t *params,
                                           const uint8_t *input,size_t input_length);
} hhsm_pkcs11_extension_t;

/*
 * PKCS#11 provider配置：
 *  - module_path非空时通过hdefaults libdl(hdlopen/hdlsym/hdlclose)动态装载模块；
 *  - functions非空时直接使用用户提供的标准CK_FUNCTION_LIST(静态/外部provider)；
 *  - 二者不能同时为空或同时设置。
 *  - mechanism_policy为HHSM_MECHANISM_POLICY_*弱/旧算法策略标志。
 *  - max_sessions/session_timeout_ms为0时使用默认值。
 *  - extension/mechanism_maps仅在创建时读取并复制，可为临时对象。
 */
typedef struct hhsm_pkcs11_config
{
    uint32_t struct_size;
    uint32_t flags;
    const char *module_path;
    const CK_FUNCTION_LIST *functions;
    uint32_t mechanism_policy;
    uint32_t max_sessions;
    uint64_t session_timeout_ms;
    void *reserved_usr;
    uint64_t reserved;
    const hhsm_pkcs11_extension_t *extension;
    const hhsm_pkcs11_mechanism_map_t *mechanism_maps;
    uint32_t mechanism_map_count;
    uint32_t reserved2;
} hhsm_pkcs11_config_t;

void hhsm_pkcs11_config_init(hhsm_pkcs11_config_t *config);
void hhsm_pkcs11_extension_init(hhsm_pkcs11_extension_t *extension);
void hhsm_pkcs11_mechanism_map_init(hhsm_pkcs11_mechanism_map_t *map);
hhsm_error_t hhsm_pkcs11_provider_create(hhsm_context_t *context,const hhsm_pkcs11_config_t *config,hhsm_provider_t **out_provider);
hhsm_error_t hhsm_pkcs11_error_from_ckr(CK_RV rv);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // HHSM_PKCS11_ENABLE

#endif // __HHSM_PKCS11_H__
