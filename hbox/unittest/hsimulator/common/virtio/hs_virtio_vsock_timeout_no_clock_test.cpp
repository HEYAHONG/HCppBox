#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(bool has_time)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    if(!has_time) g_backend.time_us = NULL;
    g_mock.time_now = 0;
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    /* 无时钟 HOST_CONNECTING 计数超时 */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS - 1u; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
        HS_VIRTIO_TEST_CHECK(g_dev.conns[0].connect_loop_count == i + 1u);
    }
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.last_peer_rst_bid == bid);
    HS_VIRTIO_TEST_CHECK(g_mock.closed_calls == 1);
    /* 清空 ctrl（REQUEST+RST） */
    for(uint32_t i = 0; i < 4 && g_dev.ctrl_count > 0; i++)
    {
        hs_vsock_publish_rx_buf(&g_dev);
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 无时钟 CLOSING 计数超时 */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    bid = g_dev.conns[0].backend_id;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            1, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS - 1u; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
        HS_VIRTIO_TEST_CHECK(g_dev.conns[0].closing_loop_count == i + 1u);
    }
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.last_peer_rst_bid == bid);
    HS_VIRTIO_TEST_CHECK(g_mock.closed_calls == 1);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 有时钟 time_us 按微秒 */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    g_mock.time_now = 5000;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].connect_start_us == 5000);
    g_mock.time_now = 5000 + HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US - 1u;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    g_mock.time_now = 5000 + HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.time_calls > 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 有时钟 CLOSING 超时 */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    bid = g_dev.conns[0].backend_id;
    g_mock.time_now = 7000;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_shutdown_event(&g_dev, bid, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].closing_start_us == 7000);
    g_mock.time_now = 7000 + HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US - 1u;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    g_mock.time_now = 7000 + HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* reset/queue_reset 清计数 */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].connect_loop_count == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    /* 重新协商就绪后再次 host_connect，计数重新从0开始 */
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].connect_loop_count == 4);
    /* queue_reset(tx) 清计数，之后仍需完整阈值才超时 */
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.queue_reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].connect_loop_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS - 1u; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    }
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
