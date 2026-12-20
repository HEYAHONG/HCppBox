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
#define HHSM_PKCS11_FLAG_NONE               (0U)
#define HHSM_PKCS11_FLAG_INIT_OS_LOCKING    (1U << 0)
#define HHSM_PKCS11_FLAG_MASK               (HHSM_PKCS11_FLAG_INIT_OS_LOCKING)

/*
 * PKCS#11 provider配置：
 *  - module_path非空时通过hdefaults libdl(hdlopen/hdlsym/hdlclose)动态装载模块；
 *  - functions非空时直接使用用户提供的标准CK_FUNCTION_LIST(静态/外部provider)；
 *  - 二者不能同时为空或同时设置。
 *  - mechanism_policy为HHSM_MECHANISM_POLICY_*弱/旧算法策略标志。
 *  - max_sessions/session_timeout_ms为0时使用默认值。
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
} hhsm_pkcs11_config_t;

void hhsm_pkcs11_config_init(hhsm_pkcs11_config_t *config);
hhsm_error_t hhsm_pkcs11_provider_create(hhsm_context_t *context,const hhsm_pkcs11_config_t *config,hhsm_provider_t **out_provider);
hhsm_error_t hhsm_pkcs11_error_from_ckr(CK_RV rv);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // HHSM_PKCS11_ENABLE

#endif // __HHSM_PKCS11_H__
