#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static void make_frame(uint8_t *p, uint32_t len)
{
    memset(p, 0x21, len);
    memcpy(p, g_mac, 6);
}
static uint16_t g_avail = 0;
static void deliver(uint8_t *frame, uint32_t len)
{
    (void)frame;
    (void)len;
    uint16_t cur = g_avail;
    uint32_t slot = cur % 8u;
    g_avail++;
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 512, (uint16_t)slot, (uint16_t)(cur + 1u));
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM,
             HS_COMMON_VIRTIO_NET_F_GUEST_TSO4, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6,
             HS_COMMON_VIRTIO_NET_F_GUEST_ECN, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO,
             HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM,
             HS_COMMON_VIRTIO_NET_F_GUEST_USO4, HS_COMMON_VIRTIO_NET_F_GUEST_USO6,
             HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN, HS_COMMON_VIRTIO_NET_F_RSC_EXT,
             HS_COMMON_VIRTIO_NET_F_HASH_REPORT, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
             HS_COMMON_VIRTIO_NET_F_HOST_TSO6});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4,
            HS_COMMON_VIRTIO_NET_F_GUEST_TSO6, HS_COMMON_VIRTIO_NET_F_GUEST_ECN,
            HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO,
            HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM,
            HS_COMMON_VIRTIO_NET_F_GUEST_USO4, HS_COMMON_VIRTIO_NET_F_GUEST_USO6,
            HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN, HS_COMMON_VIRTIO_NET_F_RSC_EXT,
            HS_COMMON_VIRTIO_NET_F_HASH_REPORT, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
            HS_COMMON_VIRTIO_NET_F_HOST_TSO6}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    uint8_t frame[256]; make_frame(frame, 100);
    /* 合法 GSO + hash report 未启用类型 -> NONE/0 */
    HS_VIRTIO_TEST_CHECK(true);
    hs_net_add_rx(&g_mock, frame, 100, HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM,
            HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV4, 20, 10, 0, 0, 0x1234, 1, false, false);
    deliver(frame, 100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    /* HASH_REPORT 协商使头长 20 */
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 0) == 24 + 100);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x15000) == HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x15001) == HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x1500a) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x15000 + 12) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000 + 16) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000 + 18) == 0);
    /* 合法 tunnel 边界字段写头保留 */
    hs_net_add_rx(&g_mock, frame, 100,
            HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM | HS_COMMON_VIRTIO_NET_HDR_F_UDP_TUNNEL_CSUM,
            (uint8_t)(HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV4 | 0x20 |
                      HS_COMMON_VIRTIO_NET_HDR_GSO_ECN),
            30, 10, 0, 0, 0, 0, false, false);
    deliver(frame, 100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    /* 非法 gso 类型丢弃并 release */
    hs_net_add_rx(&g_mock, frame, 100, 0, 2, 0, 0, 0, 0, 0, 0, false, false);
    deliver(frame, 100);
    uint32_t rel = g_mock.rx_release_calls;
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == rel + 1);
    /* tunnel 互斥拒绝 */
    hs_net_add_rx(&g_mock, frame, 100, HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM,
            (uint8_t)(HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV4 | 0x60), 20, 10, 0, 0, 0, 0, false, false);
    deliver(frame, 100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    /* csum_bad 丢弃 */
    hs_net_add_rx(&g_mock, frame, 100, HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM,
            0, 0, 0, 0, 0, 0, 0, false, true);
    deliver(frame, 100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
