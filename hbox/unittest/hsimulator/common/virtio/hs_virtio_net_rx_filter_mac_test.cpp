#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_def[6] = {0x02,0,0,0,0,1};
static const uint8_t g_uni[6] = {0x02,0,0,0,0,0x22};
static const uint8_t g_mul[6] = {0x01,0x00,0x5e,0,0,0x33};
static const uint8_t g_other[6] = {0x02,0,0,0,0,0x44};
static uint16_t g_avail; static uint32_t g_used;
static bool ctrl_mac_table(bool overflow_u)
{
    uint8_t ack, res[16]; uint32_t rlen, used;
    uint8_t data[420]; uint32_t u = overflow_u ? 65u : 1u;
    uint8_t *p = data;
    hs_common_virtio_encode_u32(p, u, false); p += 4;
    for(uint32_t i = 0; i < u; i++)
    {
        uint8_t m[6] = {0x02,0,0,0,(uint8_t)(i >> 8),(uint8_t)i};
        if(i == 0) memcpy(m, g_uni, 6);
        memcpy(p, m, 6); p += 6;
    }
    hs_common_virtio_encode_u32(p, 1, false); p += 4;
    memcpy(p, g_mul, 6); p += 6;
    uint32_t len = (uint32_t)(p - data);
    bool ok = hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 1, 0, data, len, 16,
            &ack, res, &rlen, &used);
    HS_VIRTIO_TEST_CHECK(ok);
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    return true;
}
static bool send_frame(const uint8_t dst[6])
{
    uint8_t frame[32]; memset(frame, 0x10, sizeof(frame)); memcpy(frame, dst, 6);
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
             HS_COMMON_VIRTIO_NET_F_CTRL_RX, HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX,
            HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(ctrl_mac_table(false));
    HS_VIRTIO_TEST_CHECK(send_frame(g_uni));
    HS_VIRTIO_TEST_CHECK(send_frame(g_mul));
    HS_VIRTIO_TEST_CHECK(!send_frame(g_other));
    /* 非法长度原子性 */
    uint8_t ack, res[8]; uint32_t rlen, used;
    uint8_t bad[12] = {0};
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 1, 0, bad, 12, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(send_frame(g_uni)); /* 旧表保留 */
    /* overflow 类别全接受 */
    HS_VIRTIO_TEST_CHECK(ctrl_mac_table(true));
    HS_VIRTIO_TEST_CHECK(send_frame(g_other));
    HS_VIRTIO_TEST_CHECK(send_frame(g_mul));
    /* MAC_ADDR_SET 更新配置与 generation */
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t mac[6] = {0x02,0xaa,0xbb,0xcc,0xdd,0xee};
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 1, 1, mac, 6, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.mac_calls == 1);
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.last_mac, mac, 6) == 0);
    uint8_t cfg[6];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, cfg, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 2, cfg + 2, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 4, cfg + 4, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(memcmp(cfg, mac, 6) == 0);
    /* 复位清表 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.unicast_count == 0 && g_dev.multicast_count == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
