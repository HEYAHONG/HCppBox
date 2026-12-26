#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_def[6] = {0x02,0,0,0,0,1};
static uint16_t g_avail; static uint32_t g_used;
static bool vlan_cmd(uint8_t cmd, uint16_t vid)
{
    uint8_t ack, res[8]; uint32_t rlen, used;
    uint8_t b[2]; hs_common_virtio_encode_u16(b, vid, false);
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 2, cmd, b, 2, 8,
            &ack, res, &rlen, &used));
    return ack == HS_COMMON_VIRTIO_NET_OK;
}
static bool send_vlan(bool tagged, uint16_t vid)
{
    uint8_t frame[40]; memset(frame, 0x12, sizeof(frame)); memcpy(frame, g_def, 6);
    if(tagged)
    {
        frame[12] = 0x81; frame[13] = 0x00;
        frame[14] = (uint8_t)(vid >> 8); frame[15] = (uint8_t)vid;
    }
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    uint16_t cur = g_avail++;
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
             HS_COMMON_VIRTIO_NET_F_CTRL_VLAN});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_VLAN}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    /* 未加入表：tagged 丢弃，untagged 接受 */
    HS_VIRTIO_TEST_CHECK(!send_vlan(true, 10));
    HS_VIRTIO_TEST_CHECK(send_vlan(false, 0));
    HS_VIRTIO_TEST_CHECK(vlan_cmd(HS_COMMON_VIRTIO_NET_CTRL_VLAN_ADD, 10));
    HS_VIRTIO_TEST_CHECK(send_vlan(true, 10));
    HS_VIRTIO_TEST_CHECK(!send_vlan(true, 11));
    HS_VIRTIO_TEST_CHECK(vlan_cmd(HS_COMMON_VIRTIO_NET_CTRL_VLAN_ADD, 4096) == false);
    HS_VIRTIO_TEST_CHECK(vlan_cmd(HS_COMMON_VIRTIO_NET_CTRL_VLAN_DEL, 10));
    HS_VIRTIO_TEST_CHECK(!send_vlan(true, 10));
    HS_VIRTIO_TEST_CHECK(send_vlan(false, 0));
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商 CTRL_VLAN 接受 tag */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    g_avail = 0; g_used = 0;
    HS_VIRTIO_TEST_CHECK(send_vlan(true, 11));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
