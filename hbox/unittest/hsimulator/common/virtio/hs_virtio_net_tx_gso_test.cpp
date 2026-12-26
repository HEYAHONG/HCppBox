#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool tx_try(uint8_t flags, uint8_t gso, uint16_t hdr_len, uint16_t gso_size,
        uint16_t outer_th, uint16_t inner_nh, uint32_t payload_len)
{
    uint8_t hdr[32]; uint8_t payload[256]; memset(payload, 0x33, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, flags, gso, hdr_len, gso_size, 0, 0,
            outer_th, inner_nh, 0);
    uint32_t used = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 24,
            payload, payload_len, &used) == true);
    HS_VIRTIO_TEST_CHECK(used == 0);
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
             HS_COMMON_VIRTIO_NET_F_HOST_TSO6, HS_COMMON_VIRTIO_NET_F_HOST_UFO,
             HS_COMMON_VIRTIO_NET_F_HOST_USO, HS_COMMON_VIRTIO_NET_F_HOST_ECN,
             HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO,
             HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {
            HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
            HS_COMMON_VIRTIO_NET_F_HOST_TSO6, HS_COMMON_VIRTIO_NET_F_HOST_UFO,
            HS_COMMON_VIRTIO_NET_F_HOST_USO, HS_COMMON_VIRTIO_NET_F_HOST_ECN,
            HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO,
            HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    const uint8_t need = HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM;
    /* 各 GSO 基类型合法 */
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1, 20, 10, 0, 0, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 4, 20, 10, 0, 0, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 3, 20, 10, 0, 0, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 5, 20, 10, 0, 0, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 4);
    /* GSO 无 NEEDS_CSUM 或 gso_size0 拒绝 */
    HS_VIRTIO_TEST_CHECK(tx_try(0, 1, 20, 10, 0, 0, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1, 20, 0, 0, 0, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 4);
    /* tunnel 互斥与 UDP+tunnel 组合拒绝 */
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1 | 0x60, 20, 10, 10, 20, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 3 | 0x20, 20, 10, 10, 20, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1 | 0x20, 20, 10, 200, 20, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1 | 0x20, 20, 10, 10, 100, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need | HS_COMMON_VIRTIO_NET_HDR_F_UDP_TUNNEL_CSUM,
            1, 20, 10, 0, 0, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 4);
    /* tunnel 合法与 ECN */
    HS_VIRTIO_TEST_CHECK(tx_try(need | HS_COMMON_VIRTIO_NET_HDR_F_UDP_TUNNEL_CSUM,
            1 | 0x20 | HS_COMMON_VIRTIO_NET_HDR_GSO_ECN, 20, 10, 10, 20, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 5);
    /* DATA_VALID 与 tunnel 同置拒绝 */
    HS_VIRTIO_TEST_CHECK(tx_try(need | HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID,
            1 | 0x20, 20, 10, 10, 20, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 5);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
