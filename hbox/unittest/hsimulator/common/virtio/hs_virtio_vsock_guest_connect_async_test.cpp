#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(bool ring_reset)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    if(ring_reset)
        HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
                HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM, HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    else
        HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
                HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 1);
    uint64_t token = g_mock.req_token; void *ctx = g_mock.req_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING);
    /* 错误 token/ctx 忽略 */
    hs_vsock_mock_add_comp(&g_mock, token + 1, ctx, 1, 0, 0);
    hs_vsock_mock_add_comp(&g_mock, token, (void *)((uintptr_t)ctx + 8u), 1, 0, 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 0);
    /* 正确完成 ACCEPTED */
    if(g_mock.req_bid_ptr != NULL) *g_mock.req_bid_ptr = 9;
    hs_vsock_mock_add_comp(&g_mock, token, ctx, 1, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 44);
    uint16_t typ=0, op=0;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED &&
            g_dev.conns[0].backend_id == 9);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 1 && g_mock.last_connected_bid == 9);
    /* 重复/迟到完成忽略 */
    hs_vsock_mock_add_comp(&g_mock, token, ctx, 1, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1 && hs_vsock_used_idx(&g_dev, 1) == 1);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* PENDING -> REJECTED */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 201, 101, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    token = g_mock.req_token; ctx = g_mock.req_ctx;
    hs_vsock_publish_rx_buf(&g_dev);
    hs_vsock_mock_add_comp(&g_mock, token, ctx, 1, 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* queue_reset 取消活动 request token，迟到忽略 */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 202, 102, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    token = g_mock.req_token; ctx = g_mock.req_ctx;
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == token &&
            g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_vsock_mock_add_comp(&g_mock, token, ctx, 1, 0, 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
