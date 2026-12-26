#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static uint32_t build_rss(uint8_t *out, uint16_t table0)
{
    uint8_t *p = out;
    hs_common_virtio_encode_u32(p, 1, false); p += 4;
    hs_common_virtio_encode_u16(p, 0, false); p += 2;
    hs_common_virtio_encode_u16(p, 0, false); p += 2;
    hs_common_virtio_encode_u16(p, table0, false); p += 2;
    hs_common_virtio_encode_u16(p, 2, false); p += 2;
    *p++ = 4;
    uint8_t key[4] = {1,2,3,4}; memcpy(p, key, 4); p += 4;
    return (uint32_t)(p - out);
}
static uint32_t build_ctx_add(uint8_t *out, uint16_t id, uint16_t table0)
{
    memset(out, 0, 8);
    hs_common_virtio_encode_u16(out, id, false);
    return 8 + build_rss(out + 8, table0);
}
static bool ctx_cmd(uint8_t cmd, const uint8_t *data, uint32_t len, uint32_t writable,
        uint8_t *ack, uint8_t *res, uint32_t *rlen, uint32_t *used)
{
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 4, 9, cmd, data, len,
            writable, ack, res, rlen, used));
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS,
             HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT, HS_COMMON_VIRTIO_NET_F_MQ});
    g_backend.params.max_rss_contexts = 2;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT,
            HS_COMMON_VIRTIO_NET_F_MQ}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 4, 4));
    uint8_t ack, res[64], data[128]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(ctx_cmd(0, NULL, 0, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && used == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(res, false) == 2);
    uint32_t len = build_ctx_add(data, 1, 1);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(1, data, len, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(1, data, len, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* id 非法/长度不足 */
    len = build_ctx_add(data, 0, 1);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(1, data, len, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    len = build_ctx_add(data, 3, 1);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(1, data, len, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(1, data, 4, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* MOD 已存在，更新 table */
    len = build_ctx_add(data, 1, 0); /* table0=0 unclassified=0 合法 */
    HS_VIRTIO_TEST_CHECK(ctx_cmd(2, data, len, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    len = build_ctx_add(data, 2, 0);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(2, data, len, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* 有 context 时 VQ_PAIRS_SET 拒绝 */
    uint8_t pairs[2]; hs_common_virtio_encode_u16(pairs, 2, false);
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 4, 4, 0, pairs, 2, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* DEL 不存在/存在 */
    uint8_t del[2]; hs_common_virtio_encode_u16(del, 2, false);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(3, del, 2, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    hs_common_virtio_encode_u16(del, 1, false);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(3, del, 2, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 4, 4, 0, pairs, 2, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    /* 重建后复位清理 */
    len = build_ctx_add(data, 2, 0);
    HS_VIRTIO_TEST_CHECK(ctx_cmd(1, data, len, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rss_contexts[0].used == 0 && g_dev.rss_contexts[1].used == 0);
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商 RSS_CONTEXT 时 class9 ERR */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_RSS}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 4, 4));
    HS_VIRTIO_TEST_CHECK(ctx_cmd(0, NULL, 0, 8, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
