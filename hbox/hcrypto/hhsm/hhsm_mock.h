/***************************************************************
 * Name:      hhsm_mock.h
 * Purpose:   声明HBox HSM模拟provider接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_MOCK_H__
#define __HHSM_MOCK_H__

#include "hhsm_provider.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/* 故障注入位：一般返回HHSM_ERR_PROVIDER_FAILURE，STATE_CONFLICT返回HHSM_ERR_CONFLICT。 */
#define HHSM_MOCK_FAIL_GET_INFO         (1U << 0)
#define HHSM_MOCK_FAIL_GET_SLOT_LIST    (1U << 1)
#define HHSM_MOCK_FAIL_GET_SLOT_INFO    (1U << 2)
#define HHSM_MOCK_FAIL_GET_TOKEN_INFO   (1U << 3)
#define HHSM_MOCK_FAIL_OPEN_SESSION     (1U << 4)
#define HHSM_MOCK_FAIL_CLOSE_SESSION    (1U << 5)
#define HHSM_MOCK_FAIL_GET_SESSION_INFO (1U << 6)
#define HHSM_MOCK_FAIL_LOGIN            (1U << 7)
#define HHSM_MOCK_FAIL_LOGOUT           (1U << 8)
#define HHSM_MOCK_FAIL_TOKEN_ADMIN      (1U << 9)
#define HHSM_MOCK_FAIL_ASYNC_SUBMIT     (1U << 10)
#define HHSM_MOCK_FAIL_ASYNC_POLL       (1U << 11)
#define HHSM_MOCK_FAIL_ASYNC_CANCEL     (1U << 12)
#define HHSM_MOCK_FAIL_ASYNC_RELEASE    (1U << 13)
#define HHSM_MOCK_FAIL_OBJECT_CREATE    (1U << 14)
#define HHSM_MOCK_FAIL_OBJECT_ACCESS    (1U << 15)
#define HHSM_MOCK_FAIL_OBJECT_DESTROY   (1U << 16)
#define HHSM_MOCK_FAIL_OBJECT_WRAP      (1U << 17)
#define HHSM_MOCK_FAIL_MECHANISM        (1U << 18)
#define HHSM_MOCK_FAIL_KEY_GENERATE     (1U << 19)
#define HHSM_MOCK_FAIL_STATE_READ       (1U << 20)
#define HHSM_MOCK_FAIL_STATE_WRITE      (1U << 21)
#define HHSM_MOCK_FAIL_STATE_CONFLICT   (1U << 22)
#define HHSM_MOCK_FAIL_STATEFUL_SIGN    (1U << 23)

/* 模拟provider配置。pin默认"1234"；async默认关闭；mechanism_flags显式启用弱/旧算法。 */
typedef struct hhsm_mock_config
{
    uint32_t struct_size;
    uint32_t slot_count;
    uint32_t max_sessions;
    uint64_t session_timeout_ms;
    uint8_t pin[HHSM_SOFT_PIN_MAX_LENGTH];
    uint32_t pin_length;
    uint32_t fail_mask;
    bool enable_async;
    bool async_cancel_supported;
    uint64_t async_delay_ms;
    hhsm_error_t async_result;
    uint32_t mechanism_flags;                   /**< HHSM_MECHANISM_POLICY_*弱/旧算法显式启用 */
    uint32_t reserved_mechanism;
} hhsm_mock_config_t;

void hhsm_mock_config_init(hhsm_mock_config_t *config);
hhsm_error_t hhsm_mock_provider_create(hhsm_context_t *context,const hhsm_mock_config_t *config,hhsm_provider_t **out_provider);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_MOCK_H__
