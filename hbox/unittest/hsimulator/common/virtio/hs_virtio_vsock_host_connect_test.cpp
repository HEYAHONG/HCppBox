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
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 0, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 1, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 0xffffffffull, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 0x100000002ull, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 3, &bid));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(bid != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    /* 接收 REQUEST，credit 当前设备值 */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1);
    uint64_t sc, dc; uint32_t sp, dp, len, flags, alloc, fwd; uint16_t typ, op;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 100 && dp == 200 && len == 0);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_REQUEST);
    HS_VIRTIO_TEST_CHECK(alloc == g_dev.buf_alloc && fwd == 0);
    /* guest RESPONSE -> ESTABLISHED + connected */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE,
            0, 500, 3, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].backend_id == bid);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_buf_alloc == 500 && g_dev.conns[0].guest_fwd_cnt == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 1 && g_mock.last_connected_bid == bid);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    /* guest RST -> 释放 + peer_rst/closed */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.last_peer_rst_bid == bid);
    HS_VIRTIO_TEST_CHECK(g_mock.closed_calls == 1 && g_mock.last_closed_bid == bid);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 无时钟 loop 计数超时 -> RST */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS - 1u; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    }
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* time_us 超时 */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    g_mock.time_now = 1000;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    g_mock.time_now = 1000 + HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US - 1u;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    g_mock.time_now = 1000 + HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
