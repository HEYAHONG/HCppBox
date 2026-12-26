#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS,
             HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4,
             HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
             HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_DEVICE_STATS, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM,
            HS_COMMON_VIRTIO_NET_F_GUEST_TSO4, HS_COMMON_VIRTIO_NET_F_CSUM,
            HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint8_t ack, res[32]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 8, 0, NULL, 0, 16,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(used == 9 && rlen == 8);
    uint64_t mask = hs_common_virtio_decode_u64(res, false);
    uint64_t expected = (1ULL<<0)|(1ULL<<1)|(1ULL<<2)|(1ULL<<3)|
            (1ULL<<16)|(1ULL<<17)|(1ULL<<18)|(1ULL<<19)|(1ULL<<32);
    HS_VIRTIO_TEST_CHECK(mask == expected);
    HS_VIRTIO_TEST_CHECK(g_dev.cvq_command_num == 1 && g_dev.cvq_ok_num == 1);
    /* 非法长度/容量 */
    uint8_t d[1] = {0};
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 8, 0, d, 1, 16,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 8, 0, NULL, 0, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(g_dev.cvq_command_num == 3 && g_dev.cvq_ok_num == 1);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
