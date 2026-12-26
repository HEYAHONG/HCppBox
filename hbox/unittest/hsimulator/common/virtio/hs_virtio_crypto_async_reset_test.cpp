#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    g.mock.pending_next = 1;
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 32);
    hs_crypto_test_publish_ctrl(&g, 24, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.sessions[0].state == 2);
    g.dev.data_in[0] = 0xaa;
    g.dev.data_out[0] = 0xbb;
    g.dev.ctrl_buf[0] = 0xcc;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.sessions[0].state == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.data_in[0] == 0 && g.dev.data_out[0] == 0 &&
            g.dev.ctrl_buf[0] == 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_reset == 1);
    hs_common_virtio_crypto_deinit(&g.dev);
    /* pending then reset cancels token */
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    g.mock.pending_next = 1;
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 32);
    hs_crypto_test_publish_ctrl(&g, 24, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    uint64_t tok = g.mock.last_token; void *ctx = g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel >= 1 && g.mock.last_token == tok && g.mock.last_ctx == ctx);
    g.mock.pending_valid = 1; g.mock.pending_token = tok; g.mock.pending_ctx = ctx; g.mock.completion_status = 0;
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!g.dev.slots[g.dev.max_dataqueues].in_use);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.ctrlq, &g.env) == 0);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
