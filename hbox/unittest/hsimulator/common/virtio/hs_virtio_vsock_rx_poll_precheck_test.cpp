#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool host_establish(uint32_t *bid, uint16_t type, uint32_t rp, uint32_t gp,
        uint32_t buf_alloc)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, rp, gp, type, bid));
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, gp, rp, 0, type,
            HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE, 0, buf_alloc, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    return true;
}
static bool run(void)
{
    uint32_t len, flags, alloc, fwd; uint16_t typ, op;
    /* 无 rx 槽 / <44 链跳过 / STREAM credit 不足均不调用 rx_poll */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(host_establish(&bid, 1, 100, 200, 64));
    const uint8_t d10[10] = {0,1,2,3,4,5,6,7,8,9};
    hs_vsock_mock_add_rx(&g_mock, bid, d10, 10, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0 && g_mock.rx_consume_total == 0);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 20, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0 && hs_vsock_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    /* 有槽但 credit 不足 -> 不 poll，发 CREDIT_REQUEST */
    g_dev.conns[0].guest_buf_alloc = 0;
    g_dev.conns[0].guest_fwd_cnt = 0;
    g_dev.conns[0].dev_tx_cnt = 0;
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0 && g_mock.rx_consume_total == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_request_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 2);
    /* CREDIT_UPDATE 后信用足够才 poll/rx_consume */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE, 0, 64, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_buf_alloc == 64);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 1 && g_mock.rx_consume_calls == 1 &&
            g_mock.rx_consume_total == 10);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 54);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_tx_cnt == 10);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 512u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 10);
    uint8_t got[10]; hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 512u + 44,
            got, 10);
    HS_VIRTIO_TEST_CHECK(memcmp(got, d10, 10) == 0);
    /* 部分发送：容量拆分 100 字节为 30+30+40 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE, 0, 512, 0, NULL);
    uint8_t big[100];
    for(uint32_t i = 0; i < sizeof(big); i++) big[i] = (uint8_t)(i + 0x40u);
    hs_vsock_mock_add_rx(&g_mock, bid, big, sizeof(big), 0);
    hs_vsock_publish(&g_dev, 0, 2, HS_VSOCK_TEST_RX_ADDR + 1024u, 44 + 30, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 74);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 40);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_tx_cnt == 40);
    hs_vsock_publish(&g_dev, 0, 3, HS_VSOCK_TEST_RX_ADDR + 1536u, 44 + 30, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 5);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 70);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_tx_cnt == 70);
    hs_vsock_publish(&g_dev, 0, 4, HS_VSOCK_TEST_RX_ADDR + 2048u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 6);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 84);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 110);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_tx_cnt == 110);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 4 && g_mock.rx_consume_calls == 4);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* SEQPACKET 容量拆分 flags 仅最后一块置位 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(host_establish(&bid, 2, 101, 201, 0));
    uint8_t sbig[100];
    for(uint32_t i = 0; i < sizeof(sbig); i++) sbig[i] = (uint8_t)(i + 1u);
    hs_vsock_mock_add_rx(&g_mock, bid, sbig, sizeof(sbig),
            HS_COMMON_VIRTIO_VSOCK_SEQ_EOM | HS_COMMON_VIRTIO_VSOCK_SEQ_EOR);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR + 1024u, 44 + 30, true, 0, 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 2048u, 44 + 30, true, 0, 0);
    hs_vsock_publish(&g_dev, 0, 2, HS_VSOCK_TEST_RX_ADDR + 3072u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 100 && g_dev.conns[0].dev_tx_cnt == 100);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 4);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 1024u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, &flags, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 30 && flags == 0);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 2048u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, &flags, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 30 && flags == 0);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 3072u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, &flags, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 40 &&
            flags == (HS_COMMON_VIRTIO_VSOCK_SEQ_EOM | HS_COMMON_VIRTIO_VSOCK_SEQ_EOR));
    hs_common_virtio_vsock_deinit(&g_dev);

    /* suspend_pending 不 poll 新数据；恢复后 active 才发送 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(host_establish(&bid, 1, 100, 200, 64));
    const uint8_t sd[10] = {9,8,7,6,5,4,3,2,1,0};
    hs_vsock_mock_add_rx(&g_mock, bid, sd, 10, 0);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0 && g_mock.rx_consume_total == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 2 &&
            hs_vsock_last_used_len(&g_dev, 0) == 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 1024u, 256, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 1 && g_mock.rx_consume_total == 10);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 3 &&
            hs_vsock_last_used_len(&g_dev, 0) == 54);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 1024u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 10);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
