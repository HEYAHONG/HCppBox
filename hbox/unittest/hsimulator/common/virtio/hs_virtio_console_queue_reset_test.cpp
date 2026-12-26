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
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 1, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, false, "ttyS0", 5);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add());
    /* TX 队列 reset 取消 token */
    g_mock.tx_return_mode = 1;
    uint8_t payload[8] = {1,2,3,4,5,6,7,8};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, payload, 8);
    hs_console_publish(NULL, &g_dev, 1, 0, 0x10000, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    uint64_t token = g_mock.last_token; void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].tx_count == 1);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_cancel_calls == 1 && g_mock.last_cancel_token == token &&
            g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].tx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.queue_reset_calls == 1 && g_mock.last_queue_reset == 1);
    /* RX 队列 reset 丢弃 held 槽不写 used */
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].rx_count == 1);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].rx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_queue_reset == 0);
    /* ctrl rx reset 保留待发事件待新缓冲 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 2);
    hs_console_publish(NULL, &g_dev, 2, 0, 0x12000, 128, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_rx_count == 1);
    uint32_t used_before = hs_console_used_idx(&g_dev, 2);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == used_before);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_rx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_queue_reset == 2);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(2,1)+2, 0);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 13);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME);
    /* ctrl tx reset + 无效索引 */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 3);
    HS_VIRTIO_TEST_CHECK(g_mock.last_queue_reset == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 99) == HS_COMMON_VIRTIO_ERR_QUEUE);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
