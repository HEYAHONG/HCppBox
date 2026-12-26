#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_AEAD_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_AEAD_GCM);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, VIRTIO_CRYPTO_OP_ENCRYPT);
    for(uint32_t i=0;i<16;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+40+i]=(uint8_t)i;
    hs_crypto_test_publish_ctrl(&g, 16+24+16, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    uint64_t sid = hs_m5_mem_rd64(&g.env, HS_CRYPTO_TEST_RESP);
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_AEAD_ENCRYPT, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 12);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 8);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+36, 12);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+40, 4);
    hs_crypto_test_publish_data(&g, 0, 48+16+8+4, 13);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 13);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+12) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.last_aead_args.iv_len == 12 && g.mock.last_aead_args.aad_len == 4);
    /* decrypt badmsg */
    g.mock.aead_badmsg = 1;
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_AEAD_DECRYPT, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 12);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 8);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+36, 12);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+40, 4);
    hs_crypto_test_publish_data(&g, 0, 48+16+8+4, 13);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+12) == VIRTIO_CRYPTO_BADMSG);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
