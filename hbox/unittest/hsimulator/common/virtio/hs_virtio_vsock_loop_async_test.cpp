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
            HS_COMMON_VIRTIO_F_SUSPEND, HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool run(void)
{
    uint16_t typ, op; uint32_t len, flags, alloc, fwd;
    uint64_t sc, dc; uint32_t sp, dp;
    /* queue_notify 预取 held 槽；active loop poll completion/ctrl 优先/补充 pop/event/配置缓存 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1 && hs_vsock_used_idx(&g_dev, 0) == 0);
    hs_vsock_publish(&g_dev, 2, 0, HS_VSOCK_TEST_EVENT_ADDR, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 1 && hs_vsock_used_idx(&g_dev, 2) == 0);
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST,
            0, 65536, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1 && g_dev.tx_head == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_pool[g_dev.tx_head].state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 0);
    uint64_t req_tok = g_mock.req_token; void *req_ctx = g_mock.req_ctx;
    HS_VIRTIO_TEST_CHECK(req_tok != 0 && req_ctx != NULL && g_mock.req_calls == 1);
    if(g_mock.req_bid_ptr != NULL) *g_mock.req_bid_ptr = 7;
    hs_vsock_mock_add_comp(&g_mock, req_tok + 1, req_ctx, 1, 0, 0); /* 错 token */
    hs_vsock_mock_add_comp(&g_mock, req_tok, (void *)((uintptr_t)req_ctx + 8), 1, 0, 0); /* 错 ctx */
    hs_vsock_mock_add_comp(&g_mock, req_tok, req_ctx, 1, 0, 0); /* 正确 */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 44);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 1 && g_mock.last_connected_bid == 7);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 100 && dp == 200 && len == 0);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 1 && hs_vsock_used_idx(&g_dev, 2) == 0);
    /* active loop pop 补充 rx 链（不 notify） */
    const uint8_t d4[4] = {11,12,13,14};
    hs_vsock_mock_add_rx(&g_mock, 7, d4, 4, 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 48);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 4);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 512u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 4);
    /* 事件写到已 held event 槽 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 5));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 2) == 4);
    uint8_t idbuf[4];
    hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_EVENT_ADDR, idbuf, 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(idbuf, false) ==
            HS_COMMON_VIRTIO_VSOCK_EVENT_TRANSPORT_RESET);
    /* 挂起期间缓存 cid_set，恢复后 active loop 应用并 bump */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_cid_set(&g_dev, 9));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 5 && g_dev.pending_cid_set_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 9 && !g_dev.pending_cid_set_valid);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* ctrl_out 优先于主机数据 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE,
            0, 64, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    hs_common_virtio_vsock_credit_update_event(&g_dev, bid);
    const uint8_t hd[4] = {1,2,3,4};
    hs_vsock_mock_add_rx(&g_mock, bid, hd, 4, 0);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 512u, NULL, NULL, NULL, NULL, &len,
            &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 4);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* suspend_pending loop 仅 drain：不 pop 新链/不改配置；完成 held 槽/取消 token；恢复后应用 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 201, 101, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST,
            0, 0, 0, NULL);
    uint64_t tok = g_mock.req_token; void *ctx = g_mock.req_ctx;
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1 && tok != 0);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_vsock_publish(&g_dev, 2, 0, HS_VSOCK_TEST_EVENT_ADDR, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1 && g_dev.event_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.suspend_ready(&g_dev, &g_dev.base, true) ==
            HS_COMMON_VIRTIO_SUSPEND_PENDING);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    /* 挂起期间发布新 rx 但 core 禁止 notify；cid_set 缓存 */
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_cid_set(&g_dev, 9));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3 && g_dev.pending_cid_set_valid == 1);
    uint32_t g0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == tok &&
            g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1 &&
            hs_vsock_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1 &&
            hs_vsock_last_used_len(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1 &&
            hs_vsock_last_used_len(&g_dev, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0 && g_dev.event_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3 && g_dev.pending_cid_set_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == g0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    /* 恢复：active loop 应用 cid 缓存并 pop 新 rx 链 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 9 && !g_dev.pending_cid_set_valid);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == g0 + 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1); /* active loop pop 补充新链 */
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
