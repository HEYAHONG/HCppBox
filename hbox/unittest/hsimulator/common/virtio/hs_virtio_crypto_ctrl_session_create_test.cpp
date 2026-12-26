#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    /* HASH SHA256 result 32 */
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_CREATE_SESSION, VIRTIO_CRYPTO_HASH_SHA_256, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_HASH_SHA_256);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 32);
    hs_crypto_test_publish_ctrl(&g, 24, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_OK);
    uint64_t sid = hs_m5_mem_rd64(&g.env, HS_CRYPTO_TEST_RESP);
    HS_VIRTIO_TEST_CHECK(sid != 0 && g.mock.calls_session_create == 1);
    /* CIPHER create session */
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_CIPHER_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_CIPHER_AES_CBC);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_OP_ENCRYPT);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+64, VIRTIO_CRYPTO_SYM_OP_CIPHER);
    for(uint32_t i=0;i<16;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+72+i]=(uint8_t)i;
    hs_crypto_test_publish_ctrl(&g, 88, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.last_key_len == 16 && g.mock.last_key[15] == 15);
    /* unsupported algo */
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, 30);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 32);
    hs_crypto_test_publish_ctrl(&g, 24, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_NOTSUPP);
    /* destroy session */
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_HASH_DESTROY_SESSION, 0, 0);
    hs_m5_mem_wr64(&g.env, HS_CRYPTO_TEST_REQ+16, sid);
    hs_crypto_test_publish_ctrl(&g, 24, 1);
    hs_vt_notify(&g.dev.base, g.nq);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.ctrlq, &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP) == VIRTIO_CRYPTO_OK);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
