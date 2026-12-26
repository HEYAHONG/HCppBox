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
    const uint8_t data[10] = {1,2,3,4,5,6,7,8,9,10};
    hs_console_add_rx(&g_mock, 0, data, 10);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 0);
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 0, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    hs_console_publish(NULL, &g_dev, 0, 1, 0x11100, 4, true, 0, 0);
    hs_console_publish(NULL, &g_dev, 0, 2, 0x11200, 20, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 10);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 3);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    uint32_t l1 = hs_vt_split_used_len(&g_env.mem, hs_vt_q_base(0,2), 1 % q->size);
    uint32_t l2 = hs_vt_split_used_len(&g_env.mem, hs_vt_q_base(0,2), 2 % q->size);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(l1 == 4 && l2 == 6);
    uint8_t a[4], b[6];
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x11100, a, 4);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x11200, b, 6);
    HS_VIRTIO_TEST_CHECK(memcmp(a, data, 4) == 0 && memcmp(b, data + 4, 6) == 0);
    hs_common_virtio_console_deinit(&g_dev);
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_console_add_rx(&g_mock, 0, data, 10);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK |
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
