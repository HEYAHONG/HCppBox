#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    /* guest flags=1(不再接收) -> CLOSING，停发主机 RW */
    const uint8_t hostdata[4] = {1,2,3,4};
    hs_vsock_mock_add_rx(&g_mock, bid, hostdata, 4, 0);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            1, 256, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_shutdown_flags == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.shutdown_calls == 1 && g_mock.last_shutdown_bid == bid &&
            g_mock.last_shutdown_flags == 1);
    uint32_t polls = g_mock.rx_poll_calls;
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1); /* 仅 guest_connect RESPONSE */
    /* 后续 flags=0 clear 不重置永久累积；另一方向仍可累积 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            0, 256, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_shutdown_flags == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.shutdown_calls == 2 && g_mock.last_shutdown_flags == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* guest flags=2：单方向，guest RW 被丢弃（CLOSING 简化语义）不转发 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            2, 256, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_shutdown_flags == 2);
    uint32_t tx_calls = g_mock.tx_calls;
    const uint8_t d3[3] = {5,6,7};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 3, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d3);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == tx_calls);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    /* flags=2 clear 仍不重置 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            0, 256, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_shutdown_flags == 2);
    /* 再发 flags=1 累计到 3 -> 立即 RST */
    hs_vsock_publish_rx_buf(&g_dev); /* 之前 RESPONSE 已消费? guest_connect consumed one; publish fresh RST slot */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            1, 256, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_shutdown_flags == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint16_t typ, op;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op,
            NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* HOST_CONNECTING 收 SHUTDOWN -> RST 并释放（通知 peer_rst/closed） */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint32_t hbid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &hbid));
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_publish_rx_buf(&g_dev); /* 用于 RST */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            1, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.last_peer_rst_bid == hbid);
    HS_VIRTIO_TEST_CHECK(g_mock.closed_calls == 1 && g_mock.last_closed_bid == hbid);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op,
            NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
