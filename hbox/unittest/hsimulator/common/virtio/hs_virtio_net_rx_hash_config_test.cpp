#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static uint16_t g_avail;
static bool ctrl_send(uint8_t cls, uint8_t cmd, const uint8_t *data, uint32_t len,
        uint32_t writable, uint8_t *ack)
{
    uint8_t res[32]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, cls, cmd,
            data, len, writable, ack, res, &rlen, &used));
    return true;
}
static bool get_rx_pkt(uint32_t hash_val, uint16_t hash_report)
{
    uint16_t cur = g_avail++;
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 256, (uint16_t)(cur % 8u), (uint16_t)(cur + 1u));
    hs_vt_notify(&g_dev.base, 0); /* 预取 held */
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    uint8_t frame[64]; memset(frame, 0x66, sizeof(frame)); memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, hash_val, hash_report, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_HASH_REPORT, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_HASH_REPORT,
            HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint8_t ack = 0xff;
    uint8_t data[16]; uint8_t *p = data;
    hs_common_virtio_encode_u32(p, 1, false); p += 4;
    memset(p, 0xff, 8); p += 8; /* reserved 忽略 */
    *p++ = 2; *p++ = 0xaa; *p++ = 0xbb;
    HS_VIRTIO_TEST_CHECK(ctrl_send(4, 2, data, 15, 8, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hash_calls == 1 && g_mock.last_hash_types == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_hash_key_len == 2 &&
            g_mock.last_hash_key[0] == 0xaa && g_mock.last_hash_key[1] == 0xbb);
    HS_VIRTIO_TEST_CHECK(g_dev.mq_mode == 0 && g_dev.active_tx_pairs == 1);
    /* 无效：key_len 超限/长度不符 */
    p = data; hs_common_virtio_encode_u32(p, 1, false); p += 4;
    memset(p, 0, 8); p += 8; *p++ = 41;
    HS_VIRTIO_TEST_CHECK(ctrl_send(4, 2, data, 13, 8, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(ctrl_send(4, 2, data, 14, 8, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* HASH_TUNNEL SET */
    uint8_t tb[4]; hs_common_virtio_encode_u32(tb, 3, false);
    HS_VIRTIO_TEST_CHECK(ctrl_send(7, 0, tb, 4, 8, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.tunnel_types == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.last_tunnel_types == 3);
    hs_common_virtio_encode_u32(tb, 0x200, false);
    HS_VIRTIO_TEST_CHECK(ctrl_send(7, 0, tb, 4, 8, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(g_dev.tunnel_types == 3);
    /* HASH_REPORT 映射：启用类型写 hash，未启用写 NONE/0 */
    HS_VIRTIO_TEST_CHECK(get_rx_pkt(0x1234, 1));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x15000 + 12) == 0x1234);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000 + 16) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000 + 18) == 0);
    HS_VIRTIO_TEST_CHECK(get_rx_pkt(0x1234, 2));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x15000 + 12) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000 + 16) == 0);
    /* 复位清理 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.tunnel_types == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hash_key_len == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
