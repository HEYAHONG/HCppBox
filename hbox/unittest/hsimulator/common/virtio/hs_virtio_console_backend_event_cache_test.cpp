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
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT),
            3, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, false, "ttyS0", 5);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {
            HS_COMMON_VIRTIO_CONSOLE_F_SIZE, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    /* 挂起期间缓存各类后端事件，名称复制、同端口合并最新 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_add_event(&g_dev, 2, true, "newname", 7));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_remove_event(&g_dev, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, 0, true));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, 0, false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, 0, true));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 100, 50));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 110, 55));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_input_event(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_writable(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[2].exists == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].host_open == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 80 && g_dev.rows == 24);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_add_name_len == 0 && g_dev.ports[2].pend_add == 1 &&
            g_dev.ports[2].pend_add_name_len == 7 &&
            memcmp(g_dev.ports[2].pend_add_name, "newname", 7) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].pend_remove == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_open == 1 && g_dev.ports[0].pend_open_value == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_resize == 1 && g_dev.ports[0].pend_resize_cols == 110 &&
            g_dev.ports[0].pend_resize_rows == 55);
    HS_VIRTIO_TEST_CHECK(g_mock.port_removed_calls == 0 && g_mock.port_ready_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    /* queue_reset 清对应队列挂起事件缓存 */
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_input == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_writable == 0);
    /* 恢复后活跃 loop 应用缓存 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[2].exists == 1 && g_dev.ports[2].is_console == 1 &&
            g_dev.ports[2].name_len == 7 && memcmp(g_dev.ports[2].name, "newname", 7) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_removed_calls == 1 && g_mock.last_removed_port == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].host_open == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 110 && g_dev.rows == 55);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    HS_VIRTIO_TEST_CHECK(!g_dev.ports[2].pend_add && !g_dev.ports[1].pend_remove &&
            !g_dev.ports[0].pend_open && !g_dev.ports[0].pend_resize);
    /* 设备 reset 清缓存 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 222, 99));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_resize == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_resize == 0 && g_dev.cols == 110 && g_dev.rows == 55);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
