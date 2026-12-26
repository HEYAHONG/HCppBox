#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    /* 活跃 loop 可直接 pop 补充并消费 TX/RX（未 notify） */
    uint8_t hdr[32]; uint8_t payload[32]; memset(payload, 0x31, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_NET_TEST_TX_HDR_ADDR, hdr, 12);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_NET_TEST_TX_PAYLOAD_ADDR, payload, 32);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, HS_NET_TEST_TX_HDR_ADDR, 12,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 1, HS_NET_TEST_TX_PAYLOAD_ADDR, 32, 0, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q1_AVAIL, HS_VT_Q1_USED, 0, 0, 1);
    uint8_t frame[32]; memset(frame, 0x61, sizeof(frame)); memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 256, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x6000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    /* suspend_pending 仅 drain，不 pop 新缓冲 */
    hs_net_publish_rx(&g_env, 0, 1, 0x16000, 256, 1, 2);
    hs_vt_notify(&g_dev.base, 0); /* 预取到 held */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK |
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    /* 发布新可用缓冲 B；drain 不应 pop 它 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x17000, 256, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q0_AVAIL, HS_VT_Q0_USED, 2, 2, 3);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2); /* A 完成 len0 */
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_get(&g_dev.base, 0)->inuse == 0);
    /* 挂起态 loop 不消费/不变配置 */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
