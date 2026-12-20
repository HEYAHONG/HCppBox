/***************************************************************
 * Name:      hconstanttime_test_api.c
 * Purpose:   实现常量时间内部测试统计接口(仅测试构建启用)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hconstanttime.h"

#if HCRYPTO_ENABLE_INTERNAL_TEST_API
static uint32_t hcrypto_constant_time_test_scalar_mul_count=0;
static uint32_t hcrypto_constant_time_test_modmul_count=0;
static uint32_t hcrypto_constant_time_test_modinv_count=0;

#if defined(_MSC_VER)
extern long _InterlockedIncrement(long volatile *value);
#define HCRYPTO_CT_TEST_COUNTER_INC(counter) ((void)_InterlockedIncrement((long volatile *)&(counter)))
#elif defined(__GNUC__) || defined(__clang__)
#define HCRYPTO_CT_TEST_COUNTER_INC(counter) ((void)__atomic_fetch_add(&(counter),1u,__ATOMIC_RELAXED))
#else
#define HCRYPTO_CT_TEST_COUNTER_INC(counter) ((void)(++(counter)))
#endif

void hcrypto_constant_time_test_count_inc(unsigned int id)
{
    switch(id)
    {
    case 1:
        HCRYPTO_CT_TEST_COUNTER_INC(hcrypto_constant_time_test_scalar_mul_count);
        break;
    case 2:
        HCRYPTO_CT_TEST_COUNTER_INC(hcrypto_constant_time_test_modmul_count);
        break;
    case 3:
        HCRYPTO_CT_TEST_COUNTER_INC(hcrypto_constant_time_test_modinv_count);
        break;
    default:
        break;
    }
}

void hcrypto_constant_time_test_reset_counts(void)
{
    hcrypto_constant_time_test_scalar_mul_count=0;
    hcrypto_constant_time_test_modmul_count=0;
    hcrypto_constant_time_test_modinv_count=0;
}

void hcrypto_constant_time_test_get_state(hcrypto_constant_time_test_state_t *state)
{
    if(state==NULL)
    {
        return;
    }
    uint32_t flags=0;
    if(HCRYPTO_CONSTANT_TIME)
    {
        flags|=HCRYPTO_CONSTANT_TIME_TEST_FLAG_HCRYPTO;
    }
    if(HECDSA_CONSTANT_TIME)
    {
        flags|=HCRYPTO_CONSTANT_TIME_TEST_FLAG_HECDSA;
    }
    if(HECDSA_BIN_CONSTANT_TIME)
    {
        flags|=HCRYPTO_CONSTANT_TIME_TEST_FLAG_HECDSA_BIN;
    }
    if(HSM2_CONSTANT_TIME)
    {
        flags|=HCRYPTO_CONSTANT_TIME_TEST_FLAG_HSM2;
    }
    if(HEDDSA_CONSTANT_TIME)
    {
        flags|=HCRYPTO_CONSTANT_TIME_TEST_FLAG_HEDDSA;
    }
    if(HGOST_CONSTANT_TIME)
    {
        flags|=HCRYPTO_CONSTANT_TIME_TEST_FLAG_HGOST;
    }
    state->enabled_flags=flags;
    state->scalar_mul_count=hcrypto_constant_time_test_scalar_mul_count;
    state->modmul_count=hcrypto_constant_time_test_modmul_count;
    state->modinv_count=hcrypto_constant_time_test_modinv_count;
}
#endif // HCRYPTO_ENABLE_INTERNAL_TEST_API
