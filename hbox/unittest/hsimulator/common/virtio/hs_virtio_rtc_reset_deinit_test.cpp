#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;

static bool run(void)
{
    hs_common_virtio_rtc_clock_info_t clocks[2];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);

    /* 设置 alarm 并产生 pending 请求 */
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1004u;
    opt.clock_id = 0;
    opt.flags = 1;
    opt.alarm_time = 600;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 24;
    opt.in_len = 8;
    hs_rtc_make_req(&g_env.mem, 0, 1, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_mock.read_mode[1] = HS_RTC_MOCK_PENDING;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x0001u;
    opt.clock_id = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10200;
    opt.out_len = 16;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, 1, 2, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    hs_common_virtio_rtc_notify_alarm(&g_dev, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);

    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 0);
    uint32_t irq_rises0 = g_env.irq.rises;
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.rises == irq_rises0);
    HS_VIRTIO_TEST_CHECK(g_dev.request_work_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.alarm_work_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_time == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_enabled == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[1].last_monotonic_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 0);
    /* 旧 complete 忽略，不写 used */
    hs_common_virtio_rtc_complete_read(&g_dev, ctx, token, 999);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before);
    /* 时钟集合不变，alarm 已复位 */
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    hs_rtc_make_req(&g_env.mem, 0, 1, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10110) == 0);
    /* deinit 在途 PENDING token 时调用 backend cancel */
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x0001u;
    opt.clock_id = 0;
    opt.out_addr = 0x10400;
    opt.in_addr = 0x10500;
    opt.out_len = 16;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, 1, 2, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t pend_token = g_mock.last_token;
    void *pend_ctx = g_mock.last_ctx;
    uint32_t cancels = g_mock.cancel_calls;
    hs_common_virtio_rtc_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    (void)pend_token;
    (void)pend_ctx;

    /* legacy v1 reset 后未重提交按未协商 */
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 2);
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&g_dev.base) == 0);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
