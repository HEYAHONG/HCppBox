#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static uint16_t g_avail;
static bool coal_rx(uint32_t mp, uint32_t mu)
{
    uint8_t d[8]; hs_common_virtio_encode_u32(d, mp, false);
    hs_common_virtio_encode_u32(d + 4, mu, false);
    uint8_t ack, res[8]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 6, 1, d, 8, 8,
            &ack, res, &rlen, &used));
    return ack == HS_COMMON_VIRTIO_NET_OK;
}
static bool send_one_rx(void)
{
    uint8_t frame[32]; memset(frame, 0x11, sizeof(frame)); memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    uint16_t cur = g_avail++;
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 256, (uint16_t)(cur % 8u), (uint16_t)(cur + 1u));
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool init_dev(bool has_time)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_NOTF_COAL});
    if(!has_time) g_backend.time_us = NULL;
    g_mock.time_now = 1000;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_NOTF_COAL}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    /* max_usecs=0：每包条件满足，completion defer，loop notify_used 统计中断 */
    HS_VIRTIO_TEST_CHECK(coal_rx(10, 0));
    HS_VIRTIO_TEST_CHECK(send_one_rx());
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 0);
    /* max_packets=2,max_usecs=1000：单包不通知，时间到通知 */
    HS_VIRTIO_TEST_CHECK(coal_rx(2, 1000));
    HS_VIRTIO_TEST_CHECK(send_one_rx());
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 1);
    uint32_t used_before = hs_vt_split_used_idx(&g_env.mem, 0x3000);
    HS_VIRTIO_TEST_CHECK(used_before == 2);
    g_mock.time_now = 2500;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 0);
    /* 抑制时 notify_used 返回 false，清 pending，不发中断 */
    HS_VIRTIO_TEST_CHECK(coal_rx(2, 0));
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    uint32_t avail_addr = (uint32_t)q->driver_addr;
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_virtio_test_mem_store_u16(&g_env.mem, avail_addr,
            HS_COMMON_VIRTIO_AVAIL_F_NO_INTERRUPT);
    HS_VIRTIO_TEST_CHECK(send_one_rx());
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 0);
    hs_common_virtio_net_deinit(&g_dev);
    /* time_us NULL 时只按 max_packets */
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    HS_VIRTIO_TEST_CHECK(coal_rx(2, 5000));
    HS_VIRTIO_TEST_CHECK(send_one_rx());
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 0);
    HS_VIRTIO_TEST_CHECK(send_one_rx());
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].rx_interrupts == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[0].pending_pkts == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
