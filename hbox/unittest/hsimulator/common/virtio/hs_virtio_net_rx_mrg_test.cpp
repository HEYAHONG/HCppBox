#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static void make_frame(uint8_t *p, uint32_t len)
{
    memset(p, 0x61, len);
    memcpy(p, g_mac, 6);
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_MRG_RXBUF});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_MRG_RXBUF}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    uint8_t frame[240]; make_frame(frame, 100);
    hs_net_add_rx(&g_mock, frame, 100, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x15000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x16000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 0, 0, 1);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 1, 1, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 0) == 64);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 1) == 48);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000 + 10) == 2);
    uint8_t p1[64], p2[48];
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x15000, p1, 64);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x16000, p2, 48);
    uint8_t joined[100];
    memcpy(joined, p1 + 12, 52);
    memcpy(joined + 52, p2, 48);
    HS_VIRTIO_TEST_CHECK(memcmp(joined, frame, 100) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 1);
    /* 多链容量不足：rollback 不消费、不部分写、release */
    uint8_t big[400]; make_frame(big, 300);
    hs_net_add_rx(&g_mock, big, 300, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x15000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x16000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 2, 2, 3);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 3, 3, 4);
    uint32_t rel = g_mock.rx_release_calls;
    uint32_t poll = g_mock.rx_poll_calls;
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls >= poll + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == rel + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x2000 + 2) == 4);
    /* held 槽预检不足整包丢弃不部分写 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 4, 0x17000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 5, 0x18000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 4, 4, 5);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 5, 5, 6);
    hs_vt_notify(&g_dev.base, 0); /* 预取入 held */
    hs_net_add_rx(&g_mock, big, 300, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    rel = g_mock.rx_release_calls;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == rel + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    /* 小包仍可用 held 槽交付 */
    uint8_t small_buf[32]; make_frame(small_buf, 14);
    hs_net_add_rx(&g_mock, small_buf, 14, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 2) == 12 + 14);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
