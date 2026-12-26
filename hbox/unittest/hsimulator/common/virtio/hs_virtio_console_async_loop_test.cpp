#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    const uint8_t data[4] = {9,8,7,6};
    hs_console_add_rx(&g_mock, 0, data, 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_input_event(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].rx_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 4);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 4);
    g_mock.tx_return_mode = 1;
    uint8_t msg[6] = {1,2,3,4,5,6};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, msg, 6);
    hs_console_publish(NULL, &g_dev, 1, 0, 0x10000, 6, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 0);
    g_mock.tx_return_mode = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_writable(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_accept_total == 6);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 1) == 0);
    hs_console_publish(NULL, &g_dev, 0, 1, 0x11100, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_console_add_rx(&g_mock, 0, data, 4);
    uint32_t polls = g_mock.rx_poll_calls;
    hs_console_publish(NULL, &g_dev, 0, 2, 0x11200, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK |
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 4);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    uint32_t used = hs_console_used_idx(&g_dev, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == used);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
