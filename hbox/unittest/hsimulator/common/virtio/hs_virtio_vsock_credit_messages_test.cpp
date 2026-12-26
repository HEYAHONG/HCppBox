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
    HS_VIRTIO_TEST_CHECK(init_dev(1024));
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    const uint8_t d5[5] = {1,2,3,4,5};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 5, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d5);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 5);
    /* 自动 CREDIT_UPDATE 排空 */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t sc, dc; uint32_t sp, dp, len, flags, alloc, fwd; uint16_t typ, op;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE && alloc == 1024 && fwd == 5);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 100 && dp == 200 && typ == 1 && len == 0 &&
            flags == 0);
    /* CREDIT_REQUEST -> CREDIT_UPDATE 回复字段/地址 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST,
            0, 256, 0, NULL);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 100 && dp == 200 && typ == 1 && len == 0 &&
            flags == 0 && alloc == 1024 && fwd == 5);
    /* CREDIT_UPDATE 更新并通知后端 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE,
            0, 777, 333, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_buf_alloc == 777 &&
            g_dev.conns[0].guest_fwd_cnt == 333);
    HS_VIRTIO_TEST_CHECK(g_mock.credit_calls == 2 && g_mock.last_credit_bid == bid &&
            g_mock.last_credit_alloc == 777 && g_mock.last_credit_fwd == 333);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0); /* 无回复 */
    /* credit_update_event 合并最新值发送（两次事件只发一个包） */
    hs_common_virtio_vsock_credit_update_event(&g_dev, bid);
    hs_common_virtio_vsock_credit_update_event(&g_dev, bid);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_update_pending == 1);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_update_pending == 0);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE && alloc == 1024 && fwd == 5);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 无连接/非 ESTABLISHED CREDIT_REQUEST/UPDATE -> RST */
    HS_VIRTIO_TEST_CHECK(init_dev(1024));
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE,
            0, 100, 10, NULL);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST && sc == 2 && dc == 3 &&
            sp == 100 && dp == 200 && alloc == 0 && fwd == 0);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 201, 101, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST,
            0, 0, 0, NULL);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST && sc == 2 && dc == 3 &&
            sp == 101 && dp == 201 && alloc == 0 && fwd == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
