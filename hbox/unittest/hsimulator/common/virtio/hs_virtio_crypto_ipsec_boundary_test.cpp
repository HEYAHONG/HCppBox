#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    hs_crypto_test_prepare(&g);
    g.backend.caps.services |= (1u << VIRTIO_CRYPTO_SERVICE_IPSEC);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    const hs_common_virtio_features_t *hf = hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    hs_crypto_test_data_hdr(&g, VIRTIO_CRYPTO_IPSEC_OUTBOUND, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+24, 8);
    hs_m5_mem_wr32(&g.env, HS_CRYPTO_TEST_REQ+28, 8);
    hs_crypto_test_publish_data(&g, 0, 32+8, 9);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.dataq[0], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_CRYPTO_TEST_RESP+8) == VIRTIO_CRYPTO_NOTSUPP);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
