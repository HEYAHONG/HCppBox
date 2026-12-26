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
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool run(void)
{
    uint16_t typ, op; uint32_t len, flags, alloc, fwd;
    uint64_t sc, dc; uint32_t sp, dp;
    /* rx 无槽时 tx 仍处理完成；ctrl_out 保留；随后 ctrl 优先于 host 数据 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    const uint8_t host4[4] = {1,2,3,4};
    hs_vsock_mock_add_rx(&g_mock, bid, host4, 4, 0);
    const uint8_t d3[3] = {7,8,9};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 3, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d3);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_update_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1);
    /* 两个 rx 缓冲：先发 CREDIT_UPDATE，再发 host RW */
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 1 && g_mock.rx_consume_total == 4);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE && alloc ==
            HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC && fwd == 3);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 512u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 4);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* rx held 链容量不足 44/event不足4 直接 complete0 跳过 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 20, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR, 43, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 2);
    hs_vsock_publish(&g_dev, 0, 2, HS_VSOCK_TEST_RX_ADDR, 44, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 2);
    hs_vsock_publish(&g_dev, 2, 0, HS_VSOCK_TEST_EVENT_ADDR, 3, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 2) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* tx 无槽/满时主机数据仍走 rx 槽 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint32_t hbid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &hbid));
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE,
            0, 64, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    const uint8_t hd1[4] = {4,3,2,1};
    hs_vsock_mock_add_rx(&g_mock, hbid, hd1, 4, 0);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 1 && g_mock.rx_consume_total == 4);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 2);
    /* 填满 tx queue (8槽) 首个 PENDING */
    uint8_t hdr[44];
    hs_vsock_make_hdr(hdr, 3, 2, 205, 105, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 44);
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    for(uint32_t i = 0; i < 8; i++)
    {
        hs_vsock_publish(&g_dev, 1, i, HS_VSOCK_TEST_DATA_ADDR, 44, false, 0, 0);
    }
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 8);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    const uint8_t hd2[4] = {9,8,7,6};
    hs_vsock_mock_add_rx(&g_mock, hbid, hd2, 4, 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 2 && g_mock.rx_consume_total == 8);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 48);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* ctrl_out 满时需 RST 的 tx 槽暂停不丢，腾空后完成并发送 RST */
    HS_VIRTIO_TEST_CHECK(init_dev());
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT; i++)
    {
        uint32_t bid2 = 0;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2,
                100u + i, 200u + i, 1, &bid2));
    }
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT);
    hs_vsock_make_hdr(hdr, 3, 2, 999, 111, 0, 1, 0, 0, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 44);
    hs_vsock_publish(&g_dev, 1, 0, HS_VSOCK_TEST_DATA_ADDR, 44, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 0);
    bool saw_rst = false;
    for(uint32_t i = 0; i < 20u && (g_dev.ctrl_count > 0 || g_dev.tx_count > 0); i++)
    {
        hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
        hs_vt_notify(&g_dev.base, 0);
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
        hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
                &flags, &alloc, &fwd);
        if(op == HS_COMMON_VIRTIO_VSOCK_OP_RST && sp == 111 && dp == 999 && sc == 2 && dc == 3)
        {
            saw_rst = true;
        }
    }
    HS_VIRTIO_TEST_CHECK(saw_rst);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0 && g_dev.tx_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
