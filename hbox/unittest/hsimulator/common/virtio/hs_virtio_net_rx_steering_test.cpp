#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static uint16_t g_avail_q0, g_avail_q2;
static bool ctrl_mq(uint16_t pairs)
{
    uint8_t ack, res[8]; uint32_t rlen, used;
    uint8_t data[2]; hs_common_virtio_encode_u16(data, pairs, false);
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 4, 4, 0, data, 2, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    return true;
}
static void prefetched_q(uint32_t qidx, uint64_t addr, uint16_t *avail_var)
{
    uint16_t cur = (*avail_var)++;
    hs_net_publish_rx(&g_env, qidx, 0, addr, 256, (uint16_t)(cur % 8u), (uint16_t)(cur + 1u));
    hs_vt_notify(&g_dev.base, qidx);
    if(hs_net_loop_dev(&g_dev) != HS_COMMON_VIRTIO_OK) { fprintf(stderr,"prefetch loop failed\n"); abort(); }
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_MQ});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_MQ,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 3, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 4, 4));
    HS_VIRTIO_TEST_CHECK(ctrl_mq(2));
    HS_VIRTIO_TEST_CHECK(g_mock.mq_calls == 1 && g_mock.last_tx_pairs == 2 && g_mock.last_rx_pairs == 2);
    uint8_t frame[64]; memset(frame, 0x22, sizeof(frame)); memcpy(frame, g_mac, 6);
    /* 两队列各预取缓冲，hint=1 应走 q2 */
    prefetched_q(0, 0x15000, &g_avail_q0);
    prefetched_q(2, 0x16000, &g_avail_q2);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    g_mock.rx[g_mock.rx_count - 1].pkt.queue_hint = 1;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x9000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 0);
    /* 无 hint 轮询，q0 已持有缓冲，应走 q0 */
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    /* 目标 q2 reset 后 AUTO 重选 q0 */
    prefetched_q(0, 0x15000, &g_avail_q0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    g_mock.rx[g_mock.rx_count - 1].pkt.queue_hint = 1;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 2);
    /* VQ_PAIRS_SET=1 后 disabled tx 队列不通 */
    HS_VIRTIO_TEST_CHECK(ctrl_mq(1));
    HS_VIRTIO_TEST_CHECK(g_mock.mq_calls == 2 && g_mock.last_tx_pairs == 1);
    uint8_t hdr[32]; uint8_t payload[32];
    memset(payload, 0x33, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used_len = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 3, hdr, 12, payload, 32, &used_len));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0xc000) == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
