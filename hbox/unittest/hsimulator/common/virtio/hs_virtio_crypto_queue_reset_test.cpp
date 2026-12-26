#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1, HS_COMMON_VIRTIO_CRYPTO_F_HASH_STATELESS_MODE, HS_COMMON_VIRTIO_F_RING_RESET}));
    g.mock.pending_next = 1;
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 32);
    hs_crypto_test_publish_data(&g, 0, 41, 33);
    hs_vt_notify(&g.dev.base, 0);
    uint64_t tok = g.mock.last_token; void *ctx = g.mock.last_ctx;
    hs_vt_mmio_queue_reset(&g.dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel == 1 && g.mock.last_token == tok && g.mock.last_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.dataq[0], &g.env) == 0);
    g.mock.pending_valid = 1; g.mock.pending_token = tok; g.mock.pending_ctx = ctx; g.mock.completion_status = 0;
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.dataq[0], &g.env) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base, 0) == 1);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
