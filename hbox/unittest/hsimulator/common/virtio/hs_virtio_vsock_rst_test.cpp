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
    /* 无连接 RST 忽略，不回 RST */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint32_t used_rx = hs_vsock_used_idx(&g_dev, 0);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 0 && g_mock.closed_calls == 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == used_rx);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 已建立连接 RST -> 通知并释放，不回 RST */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    uint32_t ctrl = g_dev.ctrl_count;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.last_peer_rst_bid == bid);
    HS_VIRTIO_TEST_CHECK(g_mock.closed_calls == 1 && g_mock.last_closed_bid == bid);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == ctrl);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* HOST_CONNECTING 收 RST -> 释放 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint32_t bid2 = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid2));
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.last_peer_rst_bid == bid2);
    HS_VIRTIO_TEST_CHECK(g_mock.closed_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* RST_QUEUED 防 tuple 重用；RST 写完释放槽 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid2));
    /* 先发掉初始 REQUEST */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_reset_event(&g_dev, bid2));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    uint32_t dummy = 0;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &dummy));
    /* guest REQUEST 同元组 -> RST 回复，不调用后端 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint16_t typ, op;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_mock.closed_calls == 1); /* 只通知一次 */
    /* 释放后可重用元组 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &dummy));
    hs_common_virtio_vsock_deinit(&g_dev);

    /* gen 使旧 ctrl 项失效丢弃 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid2));
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_reset_event(&g_dev, bid2)); /* 入队 RST */
    /* guest RST 立即释放并递增 gen */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    uint32_t used_rx2 = hs_vsock_used_idx(&g_dev, 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == used_rx2);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
