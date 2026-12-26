#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;
static uint16_t g_idx;

static bool send_cross(uint16_t clock_id, uint8_t hw_counter, uint8_t expect_status,
        uint64_t expect_reading, uint64_t expect_counter)
{
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x0002u;
    opt.clock_id = clock_id;
    opt.hw_counter = hw_counter;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    hs_rtc_make_req(&g_env.mem, (uint16_t)(g_idx % 4u), (uint16_t)(g_idx + 1u), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, opt.in_addr) ==
            expect_status);
    if(expect_status == 0)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, opt.in_addr + 8) ==
                expect_reading);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, opt.in_addr + 16) ==
                expect_counter);
    }
    return true;
}

static bool run(void)
{
    g_idx = 0;
    hs_common_virtio_rtc_clock_info_t clocks[1];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC, 0, 0, 0x3);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.cross_reading[0] = 0x1000;
    g_mock.cross_counter[0] = 500;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0, 0, 0x1000, 500));
    HS_VIRTIO_TEST_CHECK(g_mock.cross_calls == 1 && g_mock.last_hw_counter == 0);
    /* 同钟同 counter 回退取上次值 */
    g_mock.cross_reading[0] = 0x1001;
    g_mock.cross_counter[0] = 400;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0, 0, 0x1001, 500));
    g_mock.cross_reading[0] = 0x1002;
    g_mock.cross_counter[0] = 600;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0, 0, 0x1002, 600));
    /* 不同 counter 独立 */
    g_mock.cross_reading[0] = 0x1003;
    g_mock.cross_counter[0] = 100;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 1, 0, 0x1003, 100));
    /* 错误 */
    uint32_t calls = g_mock.cross_calls;
    HS_VIRTIO_TEST_CHECK(send_cross(4, 0, HS_COMMON_VIRTIO_RTC_S_ENODEV, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.cross_calls == calls);
    g_mock.cross_mode[0] = HS_RTC_MOCK_EOPNOTSUPP;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0, HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP, 0, 0));
    g_mock.cross_mode[0] = HS_RTC_MOCK_EINVAL;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0, HS_COMMON_VIRTIO_RTC_S_EINVAL, 0, 0));
    g_mock.cross_mode[0] = HS_RTC_MOCK_OK;
    /* cross_cap 动作不一致：回调拒绝 -> READ_CROSS EOPNOTSUPP */
    g_mock.cross_cap_mode = 1;
    g_mock.cross_calls = 0;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0, HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.cross_calls == 0);
    hs_common_virtio_rtc_deinit(&g_dev);

    /* read_cross == NULL：CROSS_CAP 0/1 OK+flag0，0xF0..FE EOPNOTSUPP，READ_CROSS EOPNOTSUPP */
    hs_vt_env_init(&g_env);
    memset(&g_mock, 0, sizeof(g_mock));
    g_mock.num_clocks = 1;
    hs_rtc_set_clock(&g_mock.clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 0, 0);
    memset(&g_backend, 0, sizeof(g_backend));
    g_backend.usr = &g_mock;
    g_backend.num_clocks = 1;
    g_backend.clocks = g_mock.clocks;
    g_backend.read_clock_snapshot = hs_rtc_mock_snapshot;
    g_backend.read_clock = hs_rtc_mock_read;
    g_backend.read_cross = NULL;
    g_backend.cross_cap = hs_rtc_mock_cross_cap;
    g_backend.cancel = hs_rtc_mock_cancel;
    g_backend.suspend = hs_rtc_mock_suspend;
    g_backend.deinit = hs_rtc_mock_deinit;
    hs_common_virtio_rtc_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_idx = 0;
    g_mock.cross_cap_mode = 2;
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1002u;
    opt.clock_id = 0;
    opt.hw_counter = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, 0, 1, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10108) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cross_cap_calls == 0);
    opt.hw_counter = 0xF0;
    hs_rtc_make_req(&g_env.mem, 1, 2, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) ==
            HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP);
    g_idx = 2;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0, HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP, 0, 0));
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0xFF, HS_COMMON_VIRTIO_RTC_S_EINVAL, 0, 0));
    hs_common_virtio_rtc_deinit(&g_dev);

    /* read_cross != NULL 且 cross_cap 报告支持 -> CROSS_CAP flag1 与 READ_CROSS 一致 */
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_idx = 0;
    g_mock.cross_cap_mode = 2;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1002u;
    opt.clock_id = 0;
    opt.hw_counter = 0xF1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, 0, 1, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10108) == 1);
    g_mock.cross_reading[0] = 12;
    g_mock.cross_counter[0] = 34;
    g_idx = 1;
    HS_VIRTIO_TEST_CHECK(send_cross(0, 0xF1, 0, 12, 34));
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
