#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool submit_one(uint8_t tag)
{
    uint8_t hdr[32]; uint8_t payload[32];
    memset(payload, tag, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used = 0xdead;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12,
            payload, sizeof(payload), &used));
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    HS_VIRTIO_TEST_CHECK(submit_one(0xa1));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    uint32_t used_idx = hs_net_used_idx(&g_env.mem, 1);
    HS_VIRTIO_TEST_CHECK(used_idx == 0);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    /* 错误 token/ctx 忽略 */
    hs_net_mock_add_comp(&g_mock, token + 1, ctx, 0, 32, 0, 0);
    hs_net_mock_add_comp(&g_mock, token, (void *)((uintptr_t)ctx + 8u), 0, 32, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 0);
    /* 正确完成 */
    hs_net_mock_add_comp(&g_mock, token, ctx, 0, 32, 1, 32);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_net_last_used_len(&g_dev, &g_env.mem, 1) == 0);
    /* 重复完成忽略 */
    hs_net_mock_add_comp(&g_mock, token, ctx, 0, 32, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 1);
    /* BLOCKED 重试同 token+ctx */
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_BLOCKED;
    g_mock.comp_count = g_mock.comp_index = 0;
    HS_VIRTIO_TEST_CHECK(submit_one(0xa2));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 2);
    uint64_t t2 = g_mock.last_token;
    void *c2 = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 1);
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_DONE;
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.last_token == t2 && g_mock.last_ctx == c2);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 2);
    /* FIFO：首包 PENDING 时第二包被持有，首包完成后才提交 */
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    g_mock.comp_count = g_mock.comp_index = 0;
    HS_VIRTIO_TEST_CHECK(submit_one(0xb1));
    uint32_t calls_after_first = g_mock.tx_calls;
    uint64_t t3 = g_mock.last_token; void *c3 = g_mock.last_ctx;
    uint8_t hdr[32]; uint8_t payload[32]; memset(payload, 0xb2, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12, payload, 32, &used));
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls_after_first);
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_DONE;
    hs_net_mock_add_comp(&g_mock, t3, c3, 0, 32, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls_after_first + 1);
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.last_payload, payload, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 4);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
