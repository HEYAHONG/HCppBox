#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_get_size() >= sizeof(hs_common_virtio_rtc_t));
    hs_vt_env_init(&g_env);
    memset(&g_backend, 0, sizeof(g_backend));
    hs_common_virtio_rtc_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_init(&g_dev, NULL, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    hs_common_virtio_rtc_clock_info_t clocks[4];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 0, 0);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC, 0, 0, 0);
    hs_rtc_set_clock(&clocks[2], HS_COMMON_VIRTIO_RTC_CLOCK_TAI, 1, 0, 0);
    hs_rtc_set_clock(&clocks[3], HS_COMMON_VIRTIO_RTC_CLOCK_UTC_SMEARED, 2, 1, 0);

    /* num_clocks 上限 */
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, HS_COMMON_VIRTIO_RTC_MAX_CLOCKS + 1u) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* 非法 smearing */
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            &clocks[2], 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* alarm_capable 但 snapshot / read_clock 缺失 */
    hs_common_virtio_rtc_clock_info_t bad[1];
    hs_rtc_set_clock(&bad[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    {
        hs_common_virtio_rtc_backend_t b;
        memset(&b, 0, sizeof(b));
        b.usr = &g_mock;
        b.num_clocks = 1;
        b.clocks = bad;
        b.read_clock_snapshot = NULL;
        b.read_clock = hs_rtc_mock_read;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_init(&g_dev, &b, &rt) ==
                HS_COMMON_VIRTIO_ERR_INVALID_ARG);
        b.read_clock = NULL;
        b.read_clock_snapshot = hs_rtc_mock_snapshot;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_init(&g_dev, &b, &rt) ==
                HS_COMMON_VIRTIO_ERR_INVALID_ARG);
        /* read_cross == NULL 且 mask!=0 */
        hs_rtc_set_clock(&bad[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 0, 1);
        b.read_clock = hs_rtc_mock_read;
        b.read_cross = NULL;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_init(&g_dev, &b, &rt) ==
                HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    }
    /* UTC_SMEARED 非法 smearing 3 */
    hs_common_virtio_rtc_clock_info_t bad_smear;
    hs_rtc_set_clock(&bad_smear, HS_COMMON_VIRTIO_RTC_CLOCK_UTC_SMEARED, 3, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            &bad_smear, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    hs_rtc_set_clock(&clocks[2], HS_COMMON_VIRTIO_RTC_CLOCK_TAI, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 4) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 17);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_size_max == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x008) == 17);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 0);
    uint8_t buf[4] = { 1, 2, 3, 4 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, buf, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x100) == 0);
    hs_common_virtio_rtc_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x004) == 1);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
