#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(uint32_t buf_alloc)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, buf_alloc);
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
    HS_VIRTIO_TEST_CHECK(init_dev(8));
    HS_VIRTIO_TEST_CHECK(g_dev.buf_alloc == 8);
    /* guest REQUEST 携带初始 guest credit -> 保存并 RESPONSE 带设备当前 credit */
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
    g_mock.req_backend_id_value = 7;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST,
            0, 1234, 56, NULL);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_buf_alloc == 1234 && g_dev.conns[0].guest_fwd_cnt == 56);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_buf_alloc == 8 && g_dev.conns[0].dev_fwd_cnt == 0);
    uint64_t sc, dc; uint32_t sp, dp, len, flags, alloc, fwd; uint16_t typ, op;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE);
    HS_VIRTIO_TEST_CHECK(alloc == 8 && fwd == 0);
    /* guest RW 更新头部 credit 并触发 credit_changed */
    const uint8_t d5[5] = {1,2,3,4,5};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 5, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 1111, 222, d5);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_buf_alloc == 1111);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_fwd_cnt == 222);
    HS_VIRTIO_TEST_CHECK(g_mock.credit_calls == 1 && g_mock.last_credit_bid == 7 &&
            g_mock.last_credit_alloc == 1111 && g_mock.last_credit_fwd == 222);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_tx_cnt == 5 && g_dev.conns[0].dev_fwd_cnt == 5);
    /* 排空自动 CREDIT_UPDATE */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE);
    HS_VIRTIO_TEST_CHECK(alloc == 8 && fwd == 5);
    /* 流控违规：PENDING 使 guest_tx_cnt 领先 dev_fwd_cnt 至满 */
    g_dev.conns[0].guest_tx_cnt = 0;
    g_dev.conns[0].dev_fwd_cnt = 0;
    g_dev.conns[0].guest_buf_alloc = 8;
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_DROPPED;
    const uint8_t d8[8] = {1,2,3,4,5,6,7,8};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 8, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 8, 0, d8);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_tx_cnt == 8 && g_dev.conns[0].dev_fwd_cnt == 0);
    uint32_t calls = g_mock.tx_calls;
    const uint8_t d1[1] = {0x55};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 1, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 8, 0, d1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls); /* 违规包不转发 */
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* diff > dev_buf_alloc（u32 模比较）也违规 */
    HS_VIRTIO_TEST_CHECK(init_dev(64));
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    hs_vsock_publish_rx_buf(&g_dev); /* 给 RST 用 */
    g_dev.conns[0].guest_tx_cnt = 0xfffffff0u;
    g_dev.conns[0].dev_fwd_cnt = 5u;
    g_dev.conns[0].guest_buf_alloc = 64;
    calls = g_mock.tx_calls;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 1, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 64, 5, d1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 所有连接关联包发送时填当前 credit；RST 无连接填0 */
    HS_VIRTIO_TEST_CHECK(init_dev(4096));
    uint32_t hbid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &hbid));
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_REQUEST && alloc == 4096 && fwd == 0);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE,
            0, 500, 10, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    const uint8_t d3[3] = {7,8,9};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 3, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 500, 10, d3);
    /* 排空 CREDIT_UPDATE，检查其当前 credit */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE && alloc == 4096 && fwd == 3);
    /* 之后的 SHUTDOWN 控制包最新 credit */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_shutdown_event(&g_dev, hbid, 1));
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN && alloc == 4096 && fwd == 3);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 无连接 CREDIT_REQUEST -> RST 且 credit 0 */
    HS_VIRTIO_TEST_CHECK(init_dev(4096));
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 333, 111, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST,
            0, 100, 20, NULL);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST && sc == 2 && dc == 3 &&
            sp == 111 && dp == 333 && alloc == 0 && fwd == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
