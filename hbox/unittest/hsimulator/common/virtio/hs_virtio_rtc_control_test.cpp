#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;

static uint16_t g_idx;
static bool send(hs_rtc_req_opt_t *opt, uint8_t expect_status)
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
    hs_common_virtio_rtc_clock_info_t clocks[4];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 0, 0x3);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_TAI, 0, 0, 0);
    hs_rtc_set_clock(&clocks[2], HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC, 0, 0, 0);
    hs_rtc_set_clock(&clocks[3], HS_COMMON_VIRTIO_RTC_CLOCK_UTC_SMEARED, 2, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 4) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.in_len = 16;

    /* CFG */
    opt.msg_type = 0x1000u;
    opt.out_len = 8;
    HS_VIRTIO_TEST_CHECK(send(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x10108) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x1010a) == 0);

    /* CLOCK_CAP 各类型/字段/保留0 */
    opt.out_len = 16;
    for(uint16_t c = 0; c < 4; c++)
    {
        memset(&opt, 0, sizeof(opt));
        opt.msg_type = 0x1001u;
        opt.clock_id = c;
        opt.out_addr = 0x10000;
        opt.in_addr = 0x10100;
        opt.out_len = 16;
        opt.in_len = 16;
        HS_VIRTIO_TEST_CHECK(send(&opt, 0));
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10108) == clocks[c].type);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10109) ==
                clocks[c].leap_second_smearing);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x1010a) == 0);
        for(uint32_t k = 11; k < 16; k++)
        {
            HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100 + k) == 0);
        }
    }
    /* 未知 clock -> ENODEV */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1001u;
    opt.clock_id = 4;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 16;
    HS_VIRTIO_TEST_CHECK(send(&opt, HS_COMMON_VIRTIO_RTC_S_ENODEV));

    /* CROSS_CAP: clock0 mask 0/1 支持，clock1 不支持 */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1002u;
    opt.clock_id = 0;
    opt.hw_counter = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 16;
    HS_VIRTIO_TEST_CHECK(send(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10108) == 1);
    opt.clock_id = 1;
    HS_VIRTIO_TEST_CHECK(send(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10108) == 0);
    opt.clock_id = 0;
    opt.hw_counter = 1;
    HS_VIRTIO_TEST_CHECK(send(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10108) == 1);
    opt.hw_counter = 2;
    HS_VIRTIO_TEST_CHECK(send(&opt, HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP));
    opt.hw_counter = 0xF0;
    HS_VIRTIO_TEST_CHECK(send(&opt, HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP));
    opt.hw_counter = 0xFF;
    HS_VIRTIO_TEST_CHECK(send(&opt, HS_COMMON_VIRTIO_RTC_S_EINVAL));

    /* num_clocks=0 CFG */
    hs_common_virtio_rtc_deinit(&g_dev);
    g_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            NULL, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1000u;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 8;
    opt.in_len = 16;
    HS_VIRTIO_TEST_CHECK(send(&opt, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x10108) == 0);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
