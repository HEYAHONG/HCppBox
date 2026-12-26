#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_MTU});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_MTU, HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    /* 另一队列 q0 rx 保持 */
    hs_net_publish_rx(&g_env, 0, 0, HS_NET_TEST_RX_PAYLOAD_ADDR, 128, 0, 1);
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    uint8_t hdr[32]; uint8_t payload[32]; memset(payload, 0x77, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used = 99;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12,
            payload, 32, &used));
    uint64_t token = g_mock.last_token; void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    /* 无效队列复位回错误 */
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 99) == HS_COMMON_VIRTIO_ERR_QUEUE);
    /* MMIO QueueReset q1 */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_token == token);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 0);
    /* 迟到完成忽略 */
    hs_net_mock_add_comp(&g_mock, token, ctx, 0, 32, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_used_idx(&g_env.mem, 1) == 0);
    /* q0 未受影响且仍可用 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) == 1);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
