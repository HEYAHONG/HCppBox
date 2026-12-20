/***************************************************************
 * Name:      hhsm_soft.h
 * Purpose:   声明HBox HSM软件参考后端接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_SOFT_H__
#define __HHSM_SOFT_H__
#include "hhsm_provider.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * 软件参考后端配置。字段为0时使用默认值（sizeof宏或默认策略）。
 */
typedef struct hhsm_soft_config
{
    uint32_t struct_size;
    uint32_t slot_count;
    uint32_t max_sessions;
    uint32_t pin_min_length;
    uint32_t pin_max_length;
    uint32_t pin_max_tries;
    uint32_t pin_hash_iterations;
    uint64_t pin_lockout_ms;
    uint64_t pin_failure_delay_ms;
    uint64_t session_timeout_ms;
    void *extension_usr;
    uint32_t reserved;
    /* 以下为追加字段；旧调用方按小struct_size传入时其余字段按0处理。 */
    uint8_t persistence_passphrase[HHSM_SOFT_PERSIST_PASSPHRASE_MAX];
    uint32_t persistence_passphrase_length;
    uint32_t persistence_kdf_iterations;
    uint64_t persistence_min_generation;
    hhsm_store_ops_t store_ops;
    void *store_usr;
    char persistence_key[HHSM_STORAGE_KEY_MAX];
    uint32_t mechanism_flags;                   /**< HHSM_MECHANISM_POLICY_*弱/旧算法显式启用 */
} hhsm_soft_config_t;

void hhsm_soft_config_init(hhsm_soft_config_t *config);
hhsm_error_t hhsm_soft_provider_create(hhsm_context_t *context,const hhsm_soft_config_t *config,hhsm_provider_t **out_provider);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_SOFT_H__
