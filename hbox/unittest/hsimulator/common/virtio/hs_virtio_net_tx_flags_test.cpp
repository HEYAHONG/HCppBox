#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static uint32_t g_pub_idx;
static bool send_hdr(uint8_t flags, uint16_t cs, uint16_t co, uint16_t hdr_len)
{
    uint8_t hdr[32]; uint8_t payload[80]; memset(payload, 0x11, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, flags, 0, hdr_len, 0, cs, co, 0, 0, 0);
    g_pub_idx++;
    uint32_t used = 0xdead;
    bool ok = hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12, payload, sizeof(payload), &used);
    HS_VIRTIO_TEST_CHECK(ok);
    HS_VIRTIO_TEST_CHECK(used == 0);
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CSUM});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CSUM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    /* 未知 flags 忽略 */
    HS_VIRTIO_TEST_CHECK(send_hdr(0x80, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_pkt.meta.flags == 0x80);
    /* NEEDS_CSUM 偏移越界拒绝 */
    HS_VIRTIO_TEST_CHECK(send_hdr(HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM, 70, 20, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    /* NEEDS_CSUM 合法 */
    HS_VIRTIO_TEST_CHECK(send_hdr(HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM, 10, 4, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 2);
    /* IPSEC 安全位忽略资源字段 */
    HS_VIRTIO_TEST_CHECK(send_hdr(HS_COMMON_VIRTIO_NET_HDR_F_SECURITY |
            HS_COMMON_VIRTIO_NET_HDR_F_SECURITY_ERR |
            HS_COMMON_VIRTIO_NET_HDR_F_SECURITY_SOFT_EXPIRY, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 3);
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商 CSUM 拒绝已知 flags */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(send_hdr(HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 0);
    HS_VIRTIO_TEST_CHECK(send_hdr(0, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
