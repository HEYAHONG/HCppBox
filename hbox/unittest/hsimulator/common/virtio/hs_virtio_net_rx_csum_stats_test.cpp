#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static uint16_t g_avail_idx;
static bool deliver(uint8_t flags, bool csum_bad)
{
    uint8_t frame[32];
    memset(frame, 0x22, sizeof(frame));
    memcpy(frame, g_mac, 6);
    bool needs = (flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) != 0;
    hs_net_add_rx(&g_mock, frame, sizeof(frame), flags, 0, 0, 0,
            needs ? 0u : 0u, needs ? 10u : 0u, 0, 0, false, csum_bad);
    uint16_t cur = g_avail_idx++;
    hs_net_publish_rx(&g_env, 0, (uint32_t)(cur % 8u),
            0x15000u + (uint32_t)(cur % 8u) * 256u, 256,
            (uint16_t)(cur % 8u), (uint16_t)(cur + 1u));
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool query_rx_csum(uint64_t *valid, uint64_t *needs, uint64_t *none, uint64_t *bad)
{
    uint8_t data[16], ack = 0, res[64];
    uint32_t rlen = 0, used = 0;
    memset(data, 0, sizeof(data));
    hs_common_virtio_encode_u16(data, 0, false);
    hs_common_virtio_encode_u64(data + 8,
            1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM, false);
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 8, 1,
            data, 16, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && rlen >= 40);
    *valid = hs_common_virtio_decode_u64(res + 8, false);
    *needs = hs_common_virtio_decode_u64(res + 16, false);
    *none = hs_common_virtio_decode_u64(res + 24, false);
    *bad = hs_common_virtio_decode_u64(res + 32, false);
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM,
             HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS});
    g_avail_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_DEVICE_STATS}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(deliver(HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID, false));
    HS_VIRTIO_TEST_CHECK(deliver(HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM, false));
    uint64_t v = 0, n = 0, none = 0, b = 0;
    HS_VIRTIO_TEST_CHECK(query_rx_csum(&v, &n, &none, &b));
    HS_VIRTIO_TEST_CHECK(v == 1 && n == 1 && none == 0 && b == 0);
    /* 无 csum flags -> none；csum_bad 丢弃 -> bad 且不计 needs */
    HS_VIRTIO_TEST_CHECK(deliver(0, false));
    HS_VIRTIO_TEST_CHECK(deliver(HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM, true));
    HS_VIRTIO_TEST_CHECK(query_rx_csum(&v, &n, &none, &b));
    HS_VIRTIO_TEST_CHECK(v == 1 && n == 1 && none == 1 && b == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_packets == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_csum_valid == 1 &&
            g_dev.qstate[0].rx_needs_csum == 1 &&
            g_dev.qstate[0].rx_csum_none == 1 &&
            g_dev.qstate[0].rx_csum_bad == 1);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
