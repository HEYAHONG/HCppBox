#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;
static uint16_t g_idx;

static bool send_req(hs_rtc_req_opt_t *opt, uint8_t expect_status)
{
    hs_rtc_make_req(&g_env.mem, (uint16_t)(g_idx % 4u), (uint16_t)(g_idx + 1u), opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, opt->in_addr) ==
            expect_status);
    return true;
}

static bool run(void)
{
    g_idx = 0;
    hs_common_virtio_rtc_clock_info_t clocks[2];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_TAI, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    hs_rtc_req_opt_t opt;

    /* 初值 0/disabled */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10110) == 0);

    /* SET_ALARM 接受任意 u64，disabled */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1004u;
    opt.clock_id = 0;
    opt.alarm_time = 0x123456789abcULL;
    opt.flags = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 24;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, 0));
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) ==
            0x123456789abcULL);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10110) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);

    /* SET_ALARM enabled 且当前已过期 -> 触发 pending */
    g_mock.snapshot_val[0] = 100;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1004u;
    opt.clock_id = 0;
    opt.alarm_time = 50;
    opt.flags = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 24;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_enabled == 1);

    /* SET_ALARM_ENABLED disable 保留时间并清 pending */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1005u;
    opt.clock_id = 0;
    opt.flags = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_time == 50);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_enabled == 0);
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 50);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10110) == 0);

    /* SET_ALARM_ENABLED enable 保留时间并触发 */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1005u;
    opt.clock_id = 0;
    opt.flags = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_time == 50);

    /* flags 保留位非 0 -> EINVAL 状态不变 */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1004u;
    opt.clock_id = 0;
    opt.alarm_time = 999;
    opt.flags = 2;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 24;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, HS_COMMON_VIRTIO_RTC_S_EINVAL));
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_time == 50);
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1005u;
    opt.clock_id = 0;
    opt.flags = 4;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, HS_COMMON_VIRTIO_RTC_S_EINVAL));
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_enabled == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_time == 50);

    /* 无 alarm 能力时钟或不存在的时钟 -> ENODEV */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, HS_COMMON_VIRTIO_RTC_S_ENODEV));
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1004u;
    opt.clock_id = 1;
    opt.alarm_time = 1;
    opt.flags = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 24;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, HS_COMMON_VIRTIO_RTC_S_ENODEV));
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1005u;
    opt.clock_id = 2;
    opt.flags = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, HS_COMMON_VIRTIO_RTC_S_ENODEV));
    hs_common_virtio_rtc_deinit(&g_dev);

    /* 未协商 F_ALARM 时 alarm 请求 ENODEV */
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_idx = 0;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, HS_COMMON_VIRTIO_RTC_S_ENODEV));
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1004u;
    opt.clock_id = 0;
    opt.alarm_time = 77;
    opt.flags = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 24;
    opt.in_len = 8;
    HS_VIRTIO_TEST_CHECK(send_req(&opt, HS_COMMON_VIRTIO_RTC_S_ENODEV));
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
