#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool send_off(uint64_t v, uint32_t len, uint8_t *ack)
{
    uint8_t data[8]; hs_common_virtio_encode_u64(data, v, false);
    uint8_t res[8]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 5, 0, data, len, 8,
            ack, res, &rlen, &used));
    return true;
}
static bool run(void)
{
    uint32_t req_bits[] = {
        HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS,
        HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4,
        HS_COMMON_VIRTIO_NET_F_GUEST_TSO6, HS_COMMON_VIRTIO_NET_F_GUEST_ECN,
        HS_COMMON_VIRTIO_NET_F_GUEST_UFO, HS_COMMON_VIRTIO_NET_F_GUEST_USO4,
        HS_COMMON_VIRTIO_NET_F_GUEST_USO6, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO,
        HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM};
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS,
             HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4,
             HS_COMMON_VIRTIO_NET_F_GUEST_TSO6, HS_COMMON_VIRTIO_NET_F_GUEST_ECN,
             HS_COMMON_VIRTIO_NET_F_GUEST_UFO, HS_COMMON_VIRTIO_NET_F_GUEST_USO4,
             HS_COMMON_VIRTIO_NET_F_GUEST_USO6, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO,
             HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {req_bits[0], req_bits[1], req_bits[2],
            req_bits[3], req_bits[4], req_bits[5], req_bits[6], req_bits[7],
            req_bits[8], req_bits[9], req_bits[10]}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint64_t expected = (1ULL<<1)|(1ULL<<7)|(1ULL<<8)|(1ULL<<9)|(1ULL<<10)|
            (1ULL<<54)|(1ULL<<55)|(1ULL<<46)|(1ULL<<47);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_offloads == expected);
    uint8_t ack = 0xff;
    uint64_t val = (1ULL<<1)|(1ULL<<7);
    HS_VIRTIO_TEST_CHECK(send_off(val, 8, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_offloads == val);
    HS_VIRTIO_TEST_CHECK(g_mock.offloads_calls == 1 && g_mock.last_offloads == val);
    /* 未协商/保留位拒绝 */
    HS_VIRTIO_TEST_CHECK(send_off(1ULL<<0, 8, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(send_off(1ULL<<20, 8, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(send_off(val, 7, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_offloads == val);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_offloads == 0);
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商 CTRL_GUEST_OFFLOADS 拒绝 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(send_off(0, 8, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
