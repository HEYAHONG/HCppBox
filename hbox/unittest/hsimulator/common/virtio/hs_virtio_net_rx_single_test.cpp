#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static void make_frame(uint8_t *p, uint32_t len, uint32_t tag)
{
    memset(p, tag, len);
    if(len >= 6) memcpy(p, g_mac, 6);
}
static bool init_dev(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint8_t frame[128]; make_frame(frame, 74, 0x41);
    hs_net_add_rx(&g_mock, frame, 74, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 128, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 0) == 12 + 74);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 1);
    uint8_t got[128];
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x15000, got, 86);
    HS_VIRTIO_TEST_CHECK(got[0] == 0 && got[1] == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000 + 10) == 1);
    HS_VIRTIO_TEST_CHECK(memcmp(got + 12, frame, 74) == 0);
    /* 多描述符 writable 链 */
    uint8_t frame2[64]; make_frame(frame2, 40, 0x52);
    hs_net_add_rx(&g_mock, frame2, 40, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x16000, 20, HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x17000, 80, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 1, 1, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 1) == 12 + 40);
    uint8_t p1[20], p2[80];
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x16000, p1, 20);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x17000, p2, 80);
    uint8_t all[52];
    memcpy(all, p1, 20); memcpy(all + 20, p2, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(all + 12, frame2, 40) == 0);
    hs_common_virtio_net_deinit(&g_dev);

    /* 容量不足：rollback 不消费且 release */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint8_t frame3[128]; make_frame(frame3, 74, 0x63);
    hs_net_add_rx(&g_mock, frame3, 74, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 20, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls >= 1);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x2000 + 2) == 1);
    hs_common_virtio_net_deinit(&g_dev);

    /* 无缓冲不调用 rx_poll */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_net_add_rx(&g_mock, frame3, 74, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 0);
    hs_common_virtio_net_deinit(&g_dev);
    /* held 槽由 loop 消费 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x18000, 128, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0); /* 无后端包，预取 held，不写 used */
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 0);
    uint8_t frame4[32]; make_frame(frame4, 20, 0x74);
    hs_net_add_rx(&g_mock, frame4, 20, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 0) == 12 + 20);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
