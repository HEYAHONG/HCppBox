#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1, HS_COMMON_VIRTIO_CRYPTO_F_HASH_STATELESS_MODE, HS_COMMON_VIRTIO_CRYPTO_F_MAC_STATELESS_MODE}));
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 32);
    for(uint32_t i=0;i<4;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+40+i]=(uint8_t)(0x40+i);
    hs_crypto_test_publish_data(&g, 0, 44, 33);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 33);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+32) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.last_src_len == 4);
    /* MAC stateless: auth key 4, src 3, result 32 */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_MAC, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_MAC_HMAC_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 3);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+36, 32);
    for(uint32_t i=0;i<7;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+40+i]=(uint8_t)(0x50+i);
    hs_crypto_test_publish_data(&g, 0, 47, 33);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 33);
    HS_VIRTIO_TEST_CHECK(g.mock.last_auth_len == 4 && g.mock.last_src_len == 3);
    g.mock.pending_next = 1;
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 32);
    g.env.mem.buf[HS_CRYPTO_TEST_REQ+40] = 0xaa;
    hs_crypto_test_publish_data(&g, 0, 41, 33);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+32) == VIRTIO_CRYPTO_OK);
    /* flag != session mode with stateless not negotiated path */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 32);
    hs_crypto_test_publish_data(&g, 0, 41, 33);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 33);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
