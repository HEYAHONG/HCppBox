#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;

static bool run(void)
{
    hs_common_virtio_rtc_clock_info_t clocks[2];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 0, 0);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_TAI, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_RTC_F_ALARM));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_RESET));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ACCESS_PLATFORM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    hs_common_virtio_rtc_deinit(&g_dev);

    /* 有 alarm 能力 -> 提供 bit0；未协商时 alarmq 不可用、alarm 请求 ENODEV */
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_TAI, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_RTC_F_ALARM));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    uint16_t idx = 0;
    /* READ_ALARM 16->24 未协商 -> ENODEV */
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1003u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 24;
    hs_rtc_make_req(&g_env.mem, idx % 4, (uint16_t)(idx + 1), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) ==
            HS_COMMON_VIRTIO_RTC_S_ENODEV);
    /* CLOCK_CAP flags ALARM_CAP 清除 */
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x1001u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, idx % 4, (uint16_t)(idx + 1), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x1010a) == 0);
    hs_common_virtio_rtc_deinit(&g_dev);

    /* 协商 bit0 后 alarmq role2/size64，ALARM_CAP 置位 */
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({ HS_COMMON_VIRTIO_RTC_F_ALARM });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 1) ==
            HS_COMMON_VIRTIO_RTC_ALARMQ_SIZE_MAX);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 0) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_rtc_deinit(&g_dev);

    /* v1 过滤现代位 + 强制 27/30 */
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_RTC_F_ALARM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_vt_legacy_guest_features(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 0);
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 0);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
