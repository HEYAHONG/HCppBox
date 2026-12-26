#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static uint16_t g_avail_q0, g_avail_q2;
static void prefetch_q(uint32_t qidx, uint64_t addr, uint16_t *var)
{
    uint16_t cur = (*var)++;
    hs_net_publish_rx(&g_env, qidx, 0, addr, 256, (uint16_t)(cur % 8u), (uint16_t)(cur + 1u));
    hs_vt_notify(&g_dev.base, qidx);
    if(hs_net_loop_dev(&g_dev) != HS_COMMON_VIRTIO_OK) { fprintf(stderr,"prefetch loop failed\n"); abort(); }
}
static uint8_t build_rss(uint8_t *out, uint32_t hash_types, uint16_t mask,
        uint16_t uc, const uint16_t *table, uint16_t len, uint16_t max_vq,
        uint8_t key_len, const uint8_t *key)
{
    uint8_t *p = out;
    hs_common_virtio_encode_u32(p, hash_types, false); p += 4;
    hs_common_virtio_encode_u16(p, mask, false); p += 2;
    hs_common_virtio_encode_u16(p, uc, false); p += 2;
    for(uint16_t i = 0; i < len; i++) { hs_common_virtio_encode_u16(p, table[i], false); p += 2; }
    hs_common_virtio_encode_u16(p, max_vq, false); p += 2;
    *p++ = key_len;
    if(key_len > 0 && key != NULL) { memcpy(p, key, key_len); p += key_len; }
    return (uint8_t)(p - out);
}
static bool rss_cmd(const uint8_t *data, uint32_t len, uint8_t *ack)
{
    uint8_t res[16]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 4, 4, 1, data, len, 16,
            ack, res, &rlen, &used));
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_HASH_REPORT});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS,
            HS_COMMON_VIRTIO_NET_F_HASH_REPORT, HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 4, 4));
    uint8_t key[4] = {1,2,3,4};
    uint16_t table[1] = {1};
    uint8_t buf[64];
    uint8_t len = build_rss(buf, 1, 0, 0, table, 1, 2, 4, key);
    uint8_t ack = 0xff;
    HS_VIRTIO_TEST_CHECK(rss_cmd(buf, len, &ack));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rss_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_rss_len == 1 && g_mock.last_rss_table[0] == 1 && g_mock.last_rss_unclassified == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.hash_calls == 1 && g_mock.last_hash_types == 1);
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.last_hash_key, key, 4) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.mq_mode == 2 && g_dev.active_tx_pairs == 2 && g_dev.active_rx_pairs == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.enabled_tx_mask == 3 && g_dev.enabled_rx_mask == 3);
    /* 包 hash_report=1 启用类型 -> table[0]=1 -> q2 */
    prefetch_q(0, 0x15000, &g_avail_q0);
    prefetch_q(2, 0x16000, &g_avail_q2);
    uint8_t frame[64]; memset(frame, 0x44, sizeof(frame)); memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, 60, 0, 0, 0, 0, 0, 0, 0x55, 1, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x9000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x9000, 0) == 20 + 60);
    /* hash_report=2 未启用 -> unclassified=0 -> q0（q0 上轮已持有缓冲） */
    hs_net_add_rx(&g_mock, frame, 60, 0, 0, 0, 0, 0, 0, 0x55, 2, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    /* RSS 目标 reset 必须丢包不重选 */
    prefetch_q(0, 0x15000, &g_avail_q0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    uint32_t rel = g_mock.rx_release_calls;
    hs_net_add_rx(&g_mock, frame, 60, 0, 0, 0, 0, 0, 0, 0x55, 1, false, false);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_release_calls == rel + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    /* 错误原子性：mask 非 2 幂 / key 超限 / hash_types 含非法位 / 长度不符 */
    uint32_t calls = g_mock.rss_calls;
    uint8_t bad[80];
    len = build_rss(bad, 1, 2, 0, table, 1, 2, 4, key); /* mask+1=3 非 2 幂 */
    HS_VIRTIO_TEST_CHECK(rss_cmd(bad, len, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    len = build_rss(bad, 0x200, 0, 0, table, 1, 2, 4, key);
    HS_VIRTIO_TEST_CHECK(rss_cmd(bad, len, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    len = build_rss(bad, 1, 0, 0, table, 1, 0, 4, key);
    HS_VIRTIO_TEST_CHECK(rss_cmd(bad, len, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    uint16_t btable[1] = {0x8000};
    len = build_rss(bad, 1, 0, 0, btable, 1, 2, 4, key);
    HS_VIRTIO_TEST_CHECK(rss_cmd(bad, len, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    uint16_t btable2[1] = {2};
    len = build_rss(bad, 1, 0, 0, btable2, 1, 2, 4, key);
    HS_VIRTIO_TEST_CHECK(rss_cmd(bad, len, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    len = build_rss(bad, 1, 0, 0, table, 1, 2, 4, key);
    HS_VIRTIO_TEST_CHECK(rss_cmd(bad, len - 1, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(g_mock.rss_calls == calls);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
