#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    hs_crypto_test_ctrl_hdr(&g, VIRTIO_CRYPTO_CIPHER_CREATE_SESSION, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+16, VIRTIO_CRYPTO_CIPHER_AES_CBC);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+20, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, VIRTIO_CRYPTO_OP_ENCRYPT);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+64, VIRTIO_CRYPTO_SYM_OP_CIPHER);
    for(uint32_t i=0;i<16;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+72+i]=(uint8_t)i;
    hs_crypto_test_publish_ctrl(&g, 88, 16);
    hs_vt_notify(&g.dev.base, g.nq);
    uint64_t sid = hs_m5_mem_rd64(&g.env, HS_CRYPTO_TEST_RESP);
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_CIPHER_ENCRYPT, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+64, VIRTIO_CRYPTO_SYM_OP_CIPHER);
    for(uint32_t i=0;i<32;i++) g.env.mem.buf[HS_CRYPTO_TEST_REQ+72+i]=(uint8_t)(i+1);
    hs_crypto_test_publish_data(&g, 0, 104, 17);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 17);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP) == 0x50);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+16) == VIRTIO_CRYPTO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.last_cipher_args.iv_len == 16 && g.mock.last_cipher_args.src_len == 16);
    /* chain session */
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_CIPHER_ENCRYPT, 0, sid, VIRTIO_CRYPTO_FLAG_SESSION_MODE);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+32, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+64, VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+40, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+44, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+48, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+52, 16);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+56, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+56, 4);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+60, 32);
    /* mismatch session sym_op_type CIPHER vs CHAIN -> ERR INVSESS? current returns ERR at outcap */
    hs_crypto_test_publish_data(&g, 0, 104, 21);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 1);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
