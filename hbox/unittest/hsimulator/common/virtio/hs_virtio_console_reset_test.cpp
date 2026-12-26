#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_add(void)
{
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    return true;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT)|
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE), 1, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, false, "ttyS0", 5);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {
            HS_COMMON_VIRTIO_CONSOLE_F_SIZE, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT,
            HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add());
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 13);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, 0, true));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 100, 50));
    /* 活动 TX token */
    g_mock.tx_return_mode = 1;
    uint8_t payload[8] = {1,2,3,4,5,6,7,8};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, payload, 8);
    hs_console_publish(NULL, &g_dev, 1, 0, 0x10000, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    uint64_t token = g_mock.last_token; void* ctx = g_mock.last_ctx;
    /* 持有一个 RX 槽与事件 */
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_cancel_calls == 1 && g_mock.last_cancel_token == token &&
            g_mock.last_cancel_ctx == ctx);
    /* 不写游客 used 环（tx used idx 仍0） */
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.driver_device_ready == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].added == 0 && g_dev.ports[0].guest_ready == 0 &&
            g_dev.ports[0].guest_open == 0 && g_dev.ports[0].name_sent == 0 &&
            g_dev.ports[0].console_sent == 0 && g_dev.ports[0].open_sent == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].exists == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].host_open == 1); /* 保留后端当前状态 */
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 100 && g_dev.rows == 50); /* 保留当前 cols/rows */
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0 && g_dev.ctrl_rx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].rx_count == 0 && g_dev.ports[0].tx_count == 0);
    /* emergency 复位后仍可用 */
    uint8_t ch = 'Q';
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 8, &ch, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.emerg_calls == 1 && g_mock.last_emerg == 'Q');
    /* deinit / reinit */
    hs_common_virtio_console_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
