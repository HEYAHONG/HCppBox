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
    uint8_t hdr[44];
    uint16_t typ, op; uint32_t len, flags, alloc, fwd;
    uint64_t sc, dc; uint32_t sp, dp;
    HS_VIRTIO_TEST_CHECK(init_dev());
    /* 短头 <44 -> used0，不转发 */
    hs_vsock_make_hdr(hdr, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 20);
    hs_vsock_publish(&g_dev, 1, 0, HS_VSOCK_TEST_DATA_ADDR, 20, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0 && g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    /* 44+len 超过可读长 -> malformed used0 不转发 */
    hs_vsock_make_hdr(hdr, 3, 2, 200, 100, 100, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW, 0, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 44);
    hs_vsock_publish(&g_dev, 1, 1, HS_VSOCK_TEST_DATA_ADDR, 44 + 10, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 0 && g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    /* RW 外 len!=0 -> malformed 丢弃不改状态 */
    uint8_t one = 0x55;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 1, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST, 0, 100, 0, &one);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 201, 101, 1, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 100, 0, &one);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0 && g_mock.req_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 4);
    /* OP_INVALID/未知 op -> RST（地址交换/type复制/len0/credit0） */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 777, 666, 0, 1, 0, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 5);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 666 && dp == 777 && len == 0 &&
            typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RST && flags == 0 && alloc == 0 && fwd == 0);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 778, 667, 0, 1, 9, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 6);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 667 && dp == 778 &&
            op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    /* 地址非法（src_cid 不匹配/高位非0）丢弃 used0 不回复 */
    hs_vsock_publish_tx_packet(&g_dev, 9, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    hs_vsock_publish_tx_packet(&g_dev, 3, 0x100000002ull, 200, 100, 0, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0 && g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 8);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    /* 错误资源返回 false 状态保持 */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 0, 100, 200, 1, NULL));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 9, NULL));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_reset_event(&g_dev, 99));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_shutdown_event(&g_dev, 99, 1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_transport_reset_event(&g_dev, 2));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_cid_set(&g_dev, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3 && g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 重复 RESPONSE -> RST 且不破坏已有 ESTABLISHED 连接 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE, 0, 64, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    const uint8_t d3[3] = {1,2,3};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 3, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d3);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
