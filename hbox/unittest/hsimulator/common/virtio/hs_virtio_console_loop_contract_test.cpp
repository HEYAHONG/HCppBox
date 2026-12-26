#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend, 1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_SIZE,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    /* 活跃 loop 直接 pop 补充 RX 槽并投递 */
    const uint8_t d[3] = {5,6,7};
    hs_console_add_rx(&g_mock, 0, d, 3);
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 3);
    /* suspend_pending 仅 drain 不消费新缓冲 */
    hs_console_publish(NULL, &g_dev, 0, 1, 0x11100, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_console_publish(NULL, &g_dev, 0, 2, 0x11200, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_get(&g_dev.base, 0)->inuse == 0);
    /* 挂起期间缓存配置事件，活跃 loop 应用 */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 111, 44));
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 80 && g_dev.rows == 24);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 80 && g_dev.rows == 24);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 111 && g_dev.rows == 44);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
