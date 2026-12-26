#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    return true;
}
static void reset_tx_queue(void)
{
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
}
static bool restore_tx_queue(void)
{
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,1)+2, 0);
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    /* request_connect PENDING -> queue_reset cancel；ctx 复用旧 token 失效 */
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1);
    uint64_t t1 = g_mock.req_token; void *ctx1 = g_mock.req_ctx;
    uint32_t conn_gen1 = g_dev.conns[0].generation;
    uint32_t slot_gen1 = g_dev.tx_pool[g_dev.tx_head].generation;
    HS_VIRTIO_TEST_CHECK(t1 != 0 && ctx1 != NULL && slot_gen1 != 0);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == t1 &&
            g_mock.last_cancel_ctx == ctx1);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(restore_tx_queue());
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    uint64_t t2 = g_mock.req_token; void *ctx2 = g_mock.req_ctx;
    HS_VIRTIO_TEST_CHECK(t2 != 0 && t2 != t1);
    HS_VIRTIO_TEST_CHECK(ctx2 == ctx1); /* tx_pool slot 指针复用 */
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].generation != conn_gen1);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_pool[g_dev.tx_head].generation != slot_gen1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING);
    /* 旧 token + 同 ctx 指针/错 ctx 的新 token 完成均忽略，不写 guest/used */
    hs_vsock_mock_add_comp(&g_mock, t1, ctx2, 1, 0, 0);
    hs_vsock_mock_add_comp(&g_mock, t2, (void *)((uintptr_t)ctx2 + 8u), 1, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 0 && hs_vsock_used_idx(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 0 && g_dev.ctrl_count == 0);
    /* 新 token+ctx 正常完成 */
    if(g_mock.req_bid_ptr != NULL) *g_mock.req_bid_ptr = 7;
    hs_vsock_mock_add_comp(&g_mock, t2, ctx2, 1, 0, 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].backend_id == 7);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 1 && g_mock.last_connected_bid == 7);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 44);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    uint16_t typ, op;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op,
            NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE);
    /* 空 tx 队列 reset 使后续 slot 回到 index0，确保前后 ctx 指针自然复用 */
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(restore_tx_queue());

    /* tx_data PENDING -> queue_reset cancel；ctx 复用旧 token 失效 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    const uint8_t d4[4] = {'a','b','c','d'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_RW, 0, 256, 0, d4);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1 && g_mock.tx_len == 4);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_data_ptr >= g_dev.tx_chunk &&
            g_mock.tx_data_ptr < g_dev.tx_chunk + sizeof(g_dev.tx_chunk));
    uint64_t tt1 = g_mock.tx_token; void *tctx1 = g_mock.tx_ctx;
    uint32_t rslot_gen1 = g_dev.tx_pool[g_dev.tx_head].generation;
    HS_VIRTIO_TEST_CHECK(tt1 != 0 && tctx1 != NULL && rslot_gen1 != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_tx_cnt == 4 && g_dev.conns[0].dev_fwd_cnt == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 2 && g_mock.last_cancel_token == tt1 &&
            g_mock.last_cancel_ctx == tctx1);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 0);
    HS_VIRTIO_TEST_CHECK(restore_tx_queue());
    hs_vsock_mock_add_comp(&g_mock, tt1, tctx1, 2, 0, 4); /* 旧 token 迟到 */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 0 && hs_vsock_used_idx(&g_dev, 1) == 1);
    /* 新 PENDING tx_data slot ctx 指针复用、新 token/generation；旧 token+同指针仍失效 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    const uint8_t d4b[4] = {'w','x','y','z'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1,
            HS_COMMON_VIRTIO_VSOCK_OP_RW, 0, 256, 0, d4b);
    uint64_t tt2 = g_mock.tx_token; void *tctx2 = g_mock.tx_ctx;
    uint32_t rslot_gen2 = g_dev.tx_pool[g_dev.tx_head].generation;
    HS_VIRTIO_TEST_CHECK(tt2 != 0 && tt2 != tt1);
    HS_VIRTIO_TEST_CHECK(tctx2 == tctx1 && rslot_gen2 != rslot_gen1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_tx_cnt == 8);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_data_ptr >= g_dev.tx_chunk &&
            g_mock.tx_data_ptr < g_dev.tx_chunk + sizeof(g_dev.tx_chunk));
    hs_vsock_mock_add_comp(&g_mock, tt1, tctx2, 2, 0, 4);
    hs_vsock_mock_add_comp(&g_mock, tt2, (void *)((uintptr_t)tctx2 + 8u), 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    hs_vsock_mock_add_comp(&g_mock, tt2, tctx2, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
