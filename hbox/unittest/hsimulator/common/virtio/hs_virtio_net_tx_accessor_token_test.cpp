#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static uint8_t g_got[64];
static bool submit(uint8_t tag)
{
    uint8_t hdr[32]; uint8_t payload[32]; memset(payload, tag, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12, payload, 32, &used));
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    HS_VIRTIO_TEST_CHECK(submit(0xa5));
    uint64_t old_token = g_mock.last_token;
    hs_common_virtio_net_tx_slot_t *old_ctx = (hs_common_virtio_net_tx_slot_t *)g_mock.last_ctx;
    hs_common_virtio_net_tx_read_fn old_read = g_mock.last_pkt.read;
    hs_common_virtio_net_tx_slot_t *old_read_ctx = g_mock.last_pkt.read_ctx;
    HS_VIRTIO_TEST_CHECK(old_token != 0 && old_read != NULL);
    HS_VIRTIO_TEST_CHECK(old_ctx != NULL && old_ctx == old_read_ctx);
    /* queue_reset 取消并失效 token */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_cancel_calls == 1);
    uint32_t reads = g_env.mem.read_calls;
    memset(g_got, 0, sizeof(g_got));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_tx_read_locked(&g_dev, old_token, 0, g_got, 16));
    HS_VIRTIO_TEST_CHECK(!old_read(old_read_ctx, old_token, 0, g_got, 16));
    HS_VIRTIO_TEST_CHECK(g_env.mem.read_calls == reads);
    /* 槽复用后旧 token 仍失败，新 token 正常 */
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    HS_VIRTIO_TEST_CHECK(submit(0x5a));
    uint64_t new_token = g_mock.last_token;
    hs_common_virtio_net_tx_slot_t *new_ctx = (hs_common_virtio_net_tx_slot_t *)g_mock.last_ctx;
    hs_common_virtio_net_tx_read_fn new_read = g_mock.last_pkt.read;
    hs_common_virtio_net_tx_slot_t *new_read_ctx = g_mock.last_pkt.read_ctx;
    HS_VIRTIO_TEST_CHECK(new_token != old_token && new_token != 0);
    HS_VIRTIO_TEST_CHECK(new_ctx == old_ctx); /* 静态槽复用 */
    reads = g_env.mem.read_calls;
    memset(g_got, 0, sizeof(g_got));
    HS_VIRTIO_TEST_CHECK(!new_read(new_ctx, old_token, 0, g_got, 16)); /* 旧 token 按值 */
    HS_VIRTIO_TEST_CHECK(g_env.mem.read_calls == reads);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_tx_read_locked(&g_dev, old_token, 0, g_got, 16));
    HS_VIRTIO_TEST_CHECK(g_env.mem.read_calls == reads);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_tx_read_locked(&g_dev, new_token, 0, g_got, 32));
    HS_VIRTIO_TEST_CHECK(g_got[0] == 0x5a && g_got[31] == 0x5a);
    HS_VIRTIO_TEST_CHECK(new_read(new_read_ctx, new_token, 0, g_got, 16));
    HS_VIRTIO_TEST_CHECK(g_env.mem.read_calls > reads);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_tx_read_locked(&g_dev, new_token, 20, g_got, 20));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
