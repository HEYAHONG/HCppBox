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
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    const uint8_t d4[4] = {'D','A','T','A'};
    /* PENDING + 错误/正确完成在同一轮 poll_completion 循环 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, d4);
    uint64_t t1 = g_mock.tx_token; void *c1 = g_mock.tx_ctx;
    uint32_t u0 = hs_vsock_used_idx(&g_dev, 1);
    uint32_t fwd0 = g_dev.conns[0].dev_fwd_cnt;
    hs_vsock_mock_add_comp(&g_mock, t1 + 1, c1, 2, 0, 4);
    hs_vsock_mock_add_comp(&g_mock, t1, (void *)((uintptr_t)c1 + 8u), 2, 0, 4);
    hs_vsock_mock_add_comp(&g_mock, t1, c1, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == u0 + 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == fwd0 + 4u);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    /* 重复完成忽略 */
    hs_vsock_mock_add_comp(&g_mock, t1, c1, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == u0 + 1u);
    /* PARTIAL 完成 -> 余下块分配新 token */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    const uint8_t d6[6] = {'A','B','C','D','E','F'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 6, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, d6);
    uint64_t t2 = g_mock.tx_token; void *c2 = g_mock.tx_ctx;
    uint32_t calls_before = g_mock.tx_calls;
    uint32_t used_before = hs_vsock_used_idx(&g_dev, 1);
    uint32_t fwd_before = g_dev.conns[0].dev_fwd_cnt;
    hs_vsock_mock_add_comp(&g_mock, t2, c2, 2, HS_COMMON_VIRTIO_VSOCK_RES_PARTIAL, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == fwd_before + 2u);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls_before + 1u); /* 余下4字节再次PENDING */
    uint64_t t3 = g_mock.tx_token; void *c3 = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(t3 != t2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_before);
    hs_vsock_mock_add_comp(&g_mock, t3, c3, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == fwd_before + 6u);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_before + 1u);
    /* BLOCKED + tx_writable 同 token/ctx 重试 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_BLOCKED;
    const uint8_t dw[4] = {'W','X','Y','Z'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, dw);
    uint64_t tb = g_mock.tx_token; void *cb = g_mock.tx_ctx;
    uint32_t calls_w = g_mock.tx_calls;
    uint32_t used_w = hs_vsock_used_idx(&g_dev, 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_w);
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
    hs_common_virtio_vsock_tx_writable(&g_dev, bid);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls_w + 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_token == tb && g_mock.tx_ctx == cb);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_w + 1u);
    /* queue_reset 取消活动 token；迟到完成忽略；新请求 token 不复用 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, dw);
    uint64_t tq = g_mock.tx_token; void *cq = g_mock.tx_ctx;
    uint32_t fwd_q = g_dev.conns[0].dev_fwd_cnt;
    uint32_t used_q = hs_vsock_used_idx(&g_dev, 1);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == tq &&
            g_mock.last_cancel_ctx == cq);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_q);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == fwd_q);
    hs_vsock_mock_add_comp(&g_mock, tq, cq, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_q);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == fwd_q);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,1)+2, 0);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, dw);
    uint64_t tn = g_mock.tx_token; void *cn = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(tn != tq && tn != 0);
    HS_VIRTIO_TEST_CHECK(cn != NULL);
    hs_vsock_mock_add_comp(&g_mock, tq, cq, 2, 0, 4); /* 旧 token 不应作用 */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == fwd_q);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_q);
    hs_vsock_mock_add_comp(&g_mock, tn, cn, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == fwd_q + 4u);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 1u);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
