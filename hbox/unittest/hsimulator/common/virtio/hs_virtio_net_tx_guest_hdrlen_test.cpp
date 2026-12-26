#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool tx_try(uint8_t flags, uint8_t gso, uint16_t hdr_len, uint32_t payload_len)
{
    uint8_t hdr[32]; uint8_t payload[128]; memset(payload, 0x44, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, flags, gso, hdr_len, 10, 0, 0, 0, 0, 0);
    uint32_t used = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12,
            payload, payload_len, &used));
    HS_VIRTIO_TEST_CHECK(used == 0);
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
             HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CSUM,
            HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    const uint8_t need = HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM;
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1, 20, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_pkt.meta.hdr_len == 20);
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1, 0, 100));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1, 101, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商 GUEST_HDRLEN 时 hdr_len=0 可接受，夸大越界拒绝 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CSUM,
            HS_COMMON_VIRTIO_NET_F_HOST_TSO4}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1, 0, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(tx_try(need, 1, 101, 100));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
