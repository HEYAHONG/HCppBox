#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_CREATE_SESSION, VIRTIO_CRYPTO_HASH_SHA_256, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 32);
    hs_crypto_test_publish_ctrl(&g, 24, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    uint64_t sid = hs_m5_mem_rd64(&g.env, HS_CRYPTO_TEST_RESP);
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 8);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 32);
    for(uint32_t i=0;i<8;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+32+i]=(uint8_t)(i+1);
    hs_crypto_test_publish_data(&g, 0, 40, 33);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 33);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+0) == 0x30);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+32) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.last_src_len == 8 && g.mock.last_src[0] == 1);
    /* session result mismatch -> error inhdr fixed offset */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 16);
    hs_crypto_test_publish_data(&g, 0, 32, 17);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+16) == VIRTIO_CRYPTO_ERR);
    /* invalid session */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_HASH, 0, 9999, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 32);
    hs_crypto_test_publish_data(&g, 0, 32, 33);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+32) == VIRTIO_CRYPTO_INVSESS);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
