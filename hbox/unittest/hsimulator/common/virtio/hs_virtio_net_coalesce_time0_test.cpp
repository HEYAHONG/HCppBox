#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static uint16_t g_avail_idx;
static bool coal_cmd(uint8_t cmd, uint32_t mp, uint32_t mu)
{
    uint8_t d[8];
    hs_common_virtio_encode_u32(d, mp, false);
    hs_common_virtio_encode_u32(d + 4, mu, false);
    uint8_t ack = 0, res[8]; uint32_t rlen = 0, used = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 6, cmd,
            d, 8, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    return true;
}
static bool init_dev(bool has_time)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_NOTF_COAL});
    if(!has_time) g_backend.time_us = NULL;
    g_avail_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_NOTF_COAL}) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    return true;
}
static bool deliver_rx(uint8_t flags, uint16_t hdr_len, uint16_t gso_size,
        uint32_t hash_value, uint16_t hash_report, bool rsc_valid, bool csum_bad)
{
    uint8_t frame[32];
    memset(frame, 0x11, sizeof(frame));
    memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), flags, 0, hdr_len, gso_size,
            0, flags == HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM ? 10u : 0u,
            hash_value, hash_report, rsc_valid, csum_bad);
    uint16_t cur = g_avail_idx++;
    hs_net_publish_rx(&g_env, 0, (uint32_t)(cur % 8u),
            0x15000u + (uint32_t)(cur % 8u) * 256u, 256,
            (uint16_t)(cur % 8u), (uint16_t)(cur + 1u));
    hs_vt_notify(&g_dev.base, 0);
    return hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK;
}
static bool run(void)
{
    /* RX coalescing 合法时间基 0：max_usecs 到期必须 flush */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    g_mock.time_now = 0;
    HS_VIRTIO_TEST_CHECK(coal_cmd(HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_RX_SET, 2, 1000));
    HS_VIRTIO_TEST_CHECK(deliver_rx(0, 0, 0, 0, 0, false, false));
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].first_pkt_us == 0 &&
            g_dev.qstate[0].first_pkt_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 0);
    g_mock.time_now = 2500;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 0 &&
            g_dev.qstate[0].first_pkt_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 1);
    /* 非0时间基同样按差值阈值 flush */
    g_mock.time_now = 10000;
    HS_VIRTIO_TEST_CHECK(deliver_rx(0, 0, 0, 0, 0, false, false));
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 1 &&
            g_dev.qstate[0].first_pkt_us == 10000 &&
            g_dev.qstate[0].first_pkt_valid == 1);
    g_mock.time_now = 10999;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 1);
    g_mock.time_now = 11000;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 2);
    hs_common_virtio_net_deinit(&g_dev);

    /* time_us=NULL 时仅按 max_packets */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    HS_VIRTIO_TEST_CHECK(coal_cmd(HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_RX_SET, 2, 1000));
    HS_VIRTIO_TEST_CHECK(deliver_rx(0, 0, 0, 0, 0, false, false));
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 1 &&
            g_dev.qstate[0].first_pkt_valid == 0);
    for(uint32_t i = 0; i < 5u; i++)
        HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 1);
    HS_VIRTIO_TEST_CHECK(deliver_rx(0, 0, 0, 0, 0, false, false));
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 0 &&
            g_dev.qstate[0].rx_interrupts == 1);
    hs_common_virtio_net_deinit(&g_dev);

    /* TX coalescing 时间基0同样修复 */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    g_mock.time_now = 0;
    HS_VIRTIO_TEST_CHECK(coal_cmd(HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_TX_SET, 2, 1000));
    uint8_t hdr[32], payload[32];
    memset(payload, 0x22, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used_len = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12,
            payload, sizeof(payload), &used_len));
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[1].pending_pkts == 1 &&
            g_dev.qstate[1].first_pkt_us == 0 &&
            g_dev.qstate[1].first_pkt_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[1].tx_interrupts == 0);
    g_mock.time_now = 1500;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[1].pending_pkts == 0 &&
            g_dev.qstate[1].first_pkt_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[1].tx_interrupts == 1);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
