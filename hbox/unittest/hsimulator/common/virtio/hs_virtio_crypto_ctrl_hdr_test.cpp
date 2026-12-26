#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    /* short readable */
    hs_crypto_test_publish_ctrl(&g, 8, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.ctrlq, &g.env) == 0);
    /* short writable for create */
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_CREATE_SESSION, 0, 0);
    hs_crypto_test_publish_ctrl(&g, 24, 8);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.ctrlq, &g.env) == 0);
    /* short writable for destroy */
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_DESTROY_SESSION, 0, 0);
    hs_crypto_test_publish_ctrl(&g, 24, 0);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.ctrlq, &g.env) == 0);
    /* unknown opcode */
    hs_crypto_test_ctrl_hdr(&g, 0x9999, 0, 0);
    hs_crypto_test_publish_ctrl(&g, 16, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.ctrlq, &g.env) == 16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_NOTSUPP);
    /* legacy 56-byte flf hash create */
    hs_crypto_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g.dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    g.nq = g.dev.max_dataqueues;
    hs_m5_q_init(&g.ctrlq, &g.dev.base, &g.env, g.nq, 8);
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 32);
    hs_crypto_test_publish_ctrl(&g, 16+56, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_OK);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
