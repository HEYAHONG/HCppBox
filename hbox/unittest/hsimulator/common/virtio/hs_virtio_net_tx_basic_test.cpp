#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    uint8_t hdr[32]; uint8_t payload[60];
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    for(uint32_t i = 0; i < sizeof(payload); i++) payload[i] = (uint8_t)(0x20 + i);
    uint32_t used_len = 99;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12,
            payload, sizeof(payload), &used_len));
    HS_VIRTIO_TEST_CHECK(used_len == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_token != 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_ctx != NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.last_pkt.meta.payload_len == sizeof(payload));
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.last_payload, payload, sizeof(payload)) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.read_ok_count == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.read_fail_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 1);
    /* 多缓冲链：头与负载分段 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, HS_NET_TEST_TX_HDR_ADDR, 6,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 1, HS_NET_TEST_TX_HDR_ADDR + 6, 6,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 2, HS_NET_TEST_TX_PAYLOAD_ADDR, 30, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_NET_TEST_TX_HDR_ADDR, hdr, 12);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_NET_TEST_TX_PAYLOAD_ADDR, payload, 30);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q1_AVAIL, HS_VT_Q1_USED, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_pkt.meta.payload_len == 30);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, HS_VT_Q1_USED, 1) == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
