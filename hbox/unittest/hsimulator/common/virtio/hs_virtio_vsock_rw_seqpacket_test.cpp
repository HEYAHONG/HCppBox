#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET,
            HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 2, 7));
    uint16_t typ, op; uint32_t len, flags, alloc, fwd;
    uint64_t sc, dc; uint32_t sp, dp;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(typ == 2 && op == HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE);
    const uint8_t d5[5] = {'a','b','c','d','e'};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 5, 2, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            HS_COMMON_VIRTIO_VSOCK_SEQ_EOM | HS_COMMON_VIRTIO_VSOCK_SEQ_EOR, 0, 0, d5);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1 && g_mock.tx_len == 5 &&
            g_mock.tx_flags == (HS_COMMON_VIRTIO_VSOCK_SEQ_EOM | HS_COMMON_VIRTIO_VSOCK_SEQ_EOR));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == 5 && memcmp(g_mock.tx_captured, d5, 5) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 5);
    /* 多 chunk：仅最后一块传 EOM flags */
    uint8_t big[1034];
    for(uint32_t i = 0; i < sizeof(big); i++) big[i] = (uint8_t)(i * 7u + 3u);
    g_mock.tx_captured_len = 0;
    g_mock.tx_flags_count = 0;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, sizeof(big), 2,
            HS_COMMON_VIRTIO_VSOCK_OP_RW, HS_COMMON_VIRTIO_VSOCK_SEQ_EOM, 0, 0, big);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_flags_count == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_flags_log[0] == 0 &&
            g_mock.tx_flags_log[1] == HS_COMMON_VIRTIO_VSOCK_SEQ_EOM);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == sizeof(big) &&
            memcmp(g_mock.tx_captured, big, sizeof(big)) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == 5 + sizeof(big));
    /* 排空 credit_update 控制包 */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* 主机数据 seqpacket flags EOM */
    const uint8_t hr[10] = {1,2,3,4,5,6,7,8,9,10};
    hs_vsock_mock_add_rx(&g_mock, 7, hr, 10, HS_COMMON_VIRTIO_VSOCK_SEQ_EOM);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 44 + 10);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(typ == 2 && op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 10 &&
            flags == HS_COMMON_VIRTIO_VSOCK_SEQ_EOM);
    /* 主机数据因容量拆分：部分块 flags=0，末块置 EOR */
    uint8_t hbig[200];
    for(uint32_t i = 0; i < sizeof(hbig); i++) hbig[i] = (uint8_t)(i + 1u);
    hs_vsock_mock_add_rx(&g_mock, 7, hbig, 200, HS_COMMON_VIRTIO_VSOCK_SEQ_EOR);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 44 + 100, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 144);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            &flags, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(len == 100 && flags == 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR, 44 + 100, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 144);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &typ, &op,
            &flags, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(len == 100 && flags == HS_COMMON_VIRTIO_VSOCK_SEQ_EOR);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total >= 210);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 未协商 SEQPACKET -> 类型 RST */
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 2, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, NULL, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(typ == 2 && op == HS_COMMON_VIRTIO_VSOCK_OP_RST);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
