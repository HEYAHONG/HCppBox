#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1, HS_COMMON_VIRTIO_CRYPTO_F_CIPHER_STATELESS_MODE}));
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_CIPHER_ENCRYPT, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_CIPHER_AES_CBC);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, VIRTIO_CRYPTO_OP_ENCRYPT);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+36, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+40, 8);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+44, 8);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+96, VIRTIO_CRYPTO_SYM_OP_CIPHER);
    for(uint32_t i=0;i<28;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+100+i]=(uint8_t)(i+0x10);
    hs_crypto_test_publish_data(&g, 0, 128, 9);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 9);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.last_cipher_args.cipher_key_len == 4);
    HS_VIRTIO_TEST_CHECK(g.mock.last_cipher_args.src_len == 8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP) == 0x50);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
