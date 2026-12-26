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
    uint32_t bid = g_dev.conns[0].backend_id;
    const uint8_t data[4] = {1,2,3,4};
    hs_vsock_mock_add_rx(&g_mock, bid, data, 4, 0);
    /* 队首44B(仅头)槽 + 后续256B槽：不得永久阻塞，应完成44B used0 后用256B发RW */
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 44, true, 0, 0);
    hs_vsock_publish(&g_dev, 0, 1, HS_VSOCK_TEST_RX_ADDR + 512u, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 1 && g_mock.rx_consume_total == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_tx_cnt == 4);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 48);
    uint16_t typ = 0, op = 0; uint32_t len = 0;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 512u, NULL, NULL, NULL, NULL,
            &len, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RW && len == 4);
    uint8_t got[4];
    hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 512u + 44, got, 4);
    HS_VIRTIO_TEST_CHECK(memcmp(got, data, 4) == 0);
    /* used 顺序：slot0=setup RESPONSE；slot1=44B槽 complete len0；slot2=256B槽 len48 */
    uint64_t ub = hs_vt_q_base(0, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, ub, 0) == 44);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, ub + 4u + 8u) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, ub, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, ub + 4u + 16u) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, ub, 2) == 48);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 无 ESTABLISHED 连接(无可发主机数据)时保留44B槽供后续控制包 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 44, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1 && hs_vsock_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1 && hs_vsock_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
