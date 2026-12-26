#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;

static bool run(void)
{
    hs_common_virtio_rtc_clock_info_t clocks[1];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    uint16_t idx = 0;
    /* CFG 请求不触发设备 generation */
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1000u;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 8;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, idx % 4, (uint16_t)(idx + 1), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    idx++;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x10108) == 1);
    /* SET_ALARM 后 reset 清 alarm 状态但时钟表不变，generation +1 */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1004u;
    opt.clock_id = 0;
    opt.alarm_time = 500;
    opt.flags = 1;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 24;
    opt.in_len = 8;
    hs_rtc_make_req(&g_env.mem, idx % 4, (uint16_t)(idx + 1), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    uint32_t gen1 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen1 + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 1) == 64);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    idx = 0;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1000u;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 8;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, 0, 1, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x10108) == 1);
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    hs_rtc_make_req(&g_env.mem, 1, 2, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10110) == 0);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
