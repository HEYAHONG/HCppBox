#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_def[6] = {0x02,0,0,0,0,1};
static const uint8_t g_bcast[6] = {0xff,0xff,0xff,0xff,0xff,0xff};
static const uint8_t g_mcast[6] = {0x01,0x00,0x5e,0,0,1};
static const uint8_t g_other[6] = {0x02,0,0,0,0,0x99};
static uint16_t g_avail;
static uint32_t g_used;
static bool ctrl(uint8_t cmd, uint8_t val)
{
    uint8_t ack = 0xff, res[8]; uint32_t rlen = 0, used = 0;
    uint8_t data[1] = {val};
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 0, cmd,
            data, 1, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(used == 1);
    return true;
}
static bool send_frame(const uint8_t dst[6])
{
    uint8_t frame[32]; memset(frame, 0x11, sizeof(frame)); memcpy(frame, dst, 6);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    uint16_t cur = g_avail; g_avail++;
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 256, (uint16_t)(cur % 8u), (uint16_t)(cur + 1u));
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    uint32_t now = hs_vt_split_used_idx(&g_env.mem, 0x3000);
    if(now > g_used) { g_used = now; return true; }
    return false;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_CTRL_RX, HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX,
            HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    /* 默认过滤 */
    HS_VIRTIO_TEST_CHECK(send_frame(g_def));
    HS_VIRTIO_TEST_CHECK(send_frame(g_bcast));
    HS_VIRTIO_TEST_CHECK(!send_frame(g_mcast));
    HS_VIRTIO_TEST_CHECK(!send_frame(g_other));
    /* promisc */
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_PROMISC, 1));
    HS_VIRTIO_TEST_CHECK(send_frame(g_mcast));
    HS_VIRTIO_TEST_CHECK(send_frame(g_other));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_PROMISC, 0));
    /* allmulti / alluni */
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_ALLMULTI, 1));
    HS_VIRTIO_TEST_CHECK(send_frame(g_mcast));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_ALLMULTI, 0));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_ALLUNI, 1));
    HS_VIRTIO_TEST_CHECK(send_frame(g_other));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_ALLUNI, 0));
    /* 抑制命令 */
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_NOBCAST, 1));
    HS_VIRTIO_TEST_CHECK(!send_frame(g_bcast));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_NOBCAST, 0));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_NOMULTI, 1));
    HS_VIRTIO_TEST_CHECK(!send_frame(g_mcast));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_NOMULTI, 0));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_NOUNI, 1));
    HS_VIRTIO_TEST_CHECK(!send_frame(g_def));
    HS_VIRTIO_TEST_CHECK(ctrl(HS_COMMON_VIRTIO_NET_CTRL_RX_NOUNI, 0));
    HS_VIRTIO_TEST_CHECK(send_frame(g_def));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
