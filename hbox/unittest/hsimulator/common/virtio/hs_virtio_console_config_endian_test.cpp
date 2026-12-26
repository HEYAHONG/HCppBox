#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT),
            2, 0x1234, 0x5678);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x34 && b[1] == 0x12);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 2, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x78 && b[1] == 0x56);
    hs_common_virtio_console_deinit(&g_dev);
    /* legacy native 配置/控制字段 */
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT),
            2, 0x1234, 0x5678);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 2, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, true) == 0x1234);
    uint32_t w0 = (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT);
    hs_vt_legacy_guest_features(&g_dev.base, w0);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0x12345678,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, true) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.driver_device_ready == 1);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
