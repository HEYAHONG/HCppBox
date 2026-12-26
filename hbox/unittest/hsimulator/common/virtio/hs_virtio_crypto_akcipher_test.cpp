#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_AKCIPHER_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_AKCIPHER_RSA);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, VIRTIO_CRYPTO_AKCIPHER_KEY_TYPE_PRIVATE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 8);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, VIRTIO_CRYPTO_RSA_PKCS1_PADDING);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, VIRTIO_CRYPTO_RSA_SHA256);
    for(uint32_t i=0;i<8;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+72+i]=(uint8_t)i;
    hs_crypto_test_publish_ctrl(&g, 80, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    uint64_t sid = hs_m5_mem_rd64(&g.env, HS_CRYPTO_TEST_RESP);
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_AKCIPHER_ENCRYPT, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 8);
    for(uint32_t i=0;i<4;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+32+i]=0x11;
    g.mock.akcipher_short = 1;
    hs_crypto_test_publish_data(&g, 0, 36, 9);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 3);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP) == 0x80);
    g.mock.akcipher_short = 0;
    /* verify: src_len=4 sig, dst_len=4 signed data */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_AKCIPHER_VERIFY, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_crypto_test_publish_data(&g, 0, 32+8, 5);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+4) == VIRTIO_CRYPTO_OK);
    g.mock.akcipher_reject = 1;
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_AKCIPHER_VERIFY, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_crypto_test_publish_data(&g, 0, 32+8, 5);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+4) == VIRTIO_CRYPTO_KEY_REJECTED);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
