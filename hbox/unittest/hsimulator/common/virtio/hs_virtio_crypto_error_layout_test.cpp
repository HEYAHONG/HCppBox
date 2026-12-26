#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1, HS_COMMON_VIRTIO_CRYPTO_F_HASH_STATELESS_MODE}));
    /* writable 0 -> used 0 */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 32);
    hs_crypto_test_publish_data(&g, 0, 41, 0);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 0);
    /* writable < outcap+1 -> used 0 */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 32);
    hs_crypto_test_publish_data(&g, 0, 41, 32);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 0);
    /* too large src -> ERR inhdr fixed offset */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 2049);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 32);
    hs_crypto_test_publish_data(&g, 0, 40+2049, 33);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+32) == VIRTIO_CRYPTO_ERR);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
