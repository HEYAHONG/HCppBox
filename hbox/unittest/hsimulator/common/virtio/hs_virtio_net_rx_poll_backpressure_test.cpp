#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static const uint8_t g_other[6] = {0x02,0,0,0,0,0x99};
static bool init_dev(bool mrg)
{
    if(mrg)
    {
        hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
                {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_MRG_RXBUF});
        HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
                HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
                HS_COMMON_VIRTIO_NET_F_MRG_RXBUF}) == HS_COMMON_VIRTIO_OK);
    }
    else
    {
        hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
                {HS_COMMON_VIRTIO_NET_F_MAC});
        HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
                HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC}) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    return true;
}
static bool run(void)
{
    uint8_t frame[160]; memset(frame, 0x12, sizeof(frame)); memcpy(frame, g_mac, 6);
    /* 无缓冲不调用 rx_poll */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    hs_net_add_rx(&g_mock, frame, 74, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 0);
    hs_common_virtio_net_deinit(&g_dev);
    /* 仅 <头长 的无效缓冲不调用 rx_poll，queue_notify 提交 used0 跳过 */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 8, 0, 1);
    hs_net_add_rx(&g_mock, frame, 74, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 0) == 0);
    hs_common_virtio_net_deinit(&g_dev);
    /* 容量不足 rollback 且 release；成功与过滤丢弃都 release */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 20, 0, 1);
    memset(frame, 0x12, sizeof(frame)); memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, 100, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls >= 1);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x2000 + 2) == 1);
    hs_common_virtio_net_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(init_dev(false));
    uint8_t good[32]; memset(good, 0x55, sizeof(good)); memcpy(good, g_mac, 6);
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 256, 0, 1);
    hs_net_add_rx(&g_mock, good, sizeof(good), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    uint8_t bad[32]; memset(bad, 0x55, sizeof(bad)); memcpy(bad, g_other, 6);
    hs_net_publish_rx(&g_env, 0, 1, 0x16000, 256, 1, 2);
    hs_net_add_rx(&g_mock, bad, sizeof(bad), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    /* 丢弃包留下的 held 缓冲可继续用于下一包 */
    hs_net_add_rx(&g_mock, good, sizeof(good), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    hs_common_virtio_net_deinit(&g_dev);

    /* MRG 多槽容量不足 rollback 不消费且 release */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x15000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x16000, 64, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 0, 0, 1);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 1, 1, 2);
    memset(frame, 0x12, sizeof(frame)); memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, 150, 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls >= 1);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x2000 + 2) == 2);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
