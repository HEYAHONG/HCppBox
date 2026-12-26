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
static bool host_established(uint32_t *bid_out)
{
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE,
            0, 64, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    if(bid_out) *bid_out = bid;
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev(4096));
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(host_established(&bid));
    hs_common_virtio_vsock_conn_t *c = &g_dev.conns[0];
    /* u32 回绕公式：dev_tx_cnt=5, guest_fwd=0xfffffff0, alloc=64 -> diff=21, free=43 */
    c->dev_tx_cnt = 5;
    c->guest_fwd_cnt = 0xfffffff0u;
    c->guest_buf_alloc = 64;
    uint8_t data[60];
    for(uint32_t i = 0; i < sizeof(data); i++) data[i] = (uint8_t)(i + 0x21u);
    hs_vsock_mock_add_rx(&g_mock, bid, data, 60, 0);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* 仅发送 43 字节 */
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 1 && g_mock.rx_consume_total == 43);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_tx_cnt == 48);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 2);
    uint32_t len; uint16_t typ, op; uint32_t alloc, fwd;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            NULL, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 43);
    uint8_t got[43]; hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 44, got, 43);
    HS_VIRTIO_TEST_CHECK(memcmp(got, data, 43) == 0);
    /* diff=64==alloc -> peer_free=0：不 rx_poll，下一轮入 CREDIT_REQUEST 一次 */
    uint32_t polls = g_mock.rx_poll_calls;
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_request_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_request_pending == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 3);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            NULL, &alloc, &fwd);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            NULL, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST && alloc == 4096 && fwd == 0);
    /* guest CREDIT_UPDATE 更新 guest credit 后恢复剩余 17 字节发送 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE,
            0, 64, 48, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_buf_alloc == 64 && g_dev.conns[0].guest_fwd_cnt == 48);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_waiting == 0);
    hs_vsock_publish(&g_dev, 0, 2, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == polls + 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 60);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_tx_cnt == 65);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 44 + 17);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 17);
    uint8_t got2[17]; hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 44, got2, 17);
    HS_VIRTIO_TEST_CHECK(memcmp(got2, data + 43, 17) == 0);

    /* dev_tx_cnt u32 回绕 + 任意 guest 包更新 credit 恢复 */
    c->dev_tx_cnt = 0xfffffffcU;
    c->guest_fwd_cnt = 0xfffffff0U;
    c->guest_buf_alloc = 64;
    uint8_t d8[8] = {1,2,3,4,5,6,7,8};
    hs_vsock_mock_add_rx(&g_mock, bid, d8, 8, 0);
    hs_vsock_publish(&g_dev, 0, 3, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(c->dev_tx_cnt == 4u);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 68);
    /* 信用不足：diff>alloc -> 0，不调用 rx_poll */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 64, 0, NULL);
    c->dev_tx_cnt = 200;
    c->guest_fwd_cnt = 0;
    c->guest_buf_alloc = 64;
    c->credit_waiting = 1; /* 模拟已等待，不再发新 CREDIT_REQUEST */
    c->credit_request_pending = 0;
    uint8_t more[5] = {9,8,7,6,5};
    hs_vsock_mock_add_rx(&g_mock, bid, more, 5, 0);
    polls = g_mock.rx_poll_calls;
    uint64_t used_before = hs_vsock_used_idx(&g_dev, 0);
    hs_vsock_publish(&g_dev, 0, 4, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == used_before);
    /* 任意 guest RW len0 更新 credit 字段后恢复 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 64, 195, NULL);
    HS_VIRTIO_TEST_CHECK(c->guest_fwd_cnt == 195);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == polls + 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 73);
    HS_VIRTIO_TEST_CHECK(c->dev_tx_cnt == 205);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
