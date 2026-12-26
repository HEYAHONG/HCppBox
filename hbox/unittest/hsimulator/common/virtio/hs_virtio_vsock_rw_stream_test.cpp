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
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    const uint8_t d1[4] = {'a','b','c','d'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, d1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1 && g_mock.tx_len == 4 && g_mock.tx_flags == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == 4 && memcmp(g_mock.tx_captured, d1, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_tx_cnt == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_update_pending == 1);
    /* STREAM flags 无关，tx_data flags=0 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            HS_COMMON_VIRTIO_VSOCK_SEQ_EOM | HS_COMMON_VIRTIO_VSOCK_SEQ_EOR, 65536, 0, d1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 2 && g_mock.tx_flags == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 8);
    /* PARTIAL 分块推进 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PARTIAL;
    g_mock.tx_partial_bytes = 2;
    const uint8_t d5[5] = {1,2,3,4,5};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 5, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, d5);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls >= 3);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 13);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 4);
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
    /* BLOCKED 保留 token/ctx，loop 重试 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_BLOCKED;
    const uint8_t d4[4] = {'w','x','y','z'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, d4);
    uint32_t calls = g_mock.tx_calls;
    uint64_t bt = g_mock.tx_token; void *bc = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 4);
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_token == bt && g_mock.tx_ctx == bc);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 17);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 5);
    /* PENDING completion */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    const uint8_t d4b[4] = {'p','q','r','s'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, d4b);
    uint64_t pt = g_mock.tx_token; void *pc = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 5);
    hs_vsock_mock_add_comp(&g_mock, pt, pc, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == 6);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 21);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 非 ESTABLISHED RW -> RST */
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint8_t dr[3] = {1,2,3};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 3, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, dr);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint16_t typ, op;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* CLOSING RW 丢弃不转发不回复 RST */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            1, 65536, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    uint32_t calls2 = g_mock.tx_calls;
    uint32_t used_tx = hs_vsock_used_idx(&g_dev, 1);
    uint32_t used_rx = hs_vsock_used_idx(&g_dev, 0);
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 3, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 65536, 0, dr);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_tx + 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == used_rx);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
