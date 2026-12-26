#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1,
        HS_COMMON_VIRTIO_CRYPTO_F_CIPHER_STATELESS_MODE, HS_COMMON_VIRTIO_CRYPTO_F_HASH_STATELESS_MODE,
        HS_COMMON_VIRTIO_CRYPTO_F_MAC_STATELESS_MODE, HS_COMMON_VIRTIO_CRYPTO_F_AEAD_STATELESS_MODE,
        HS_COMMON_VIRTIO_CRYPTO_F_AKCIPHER_STATELESS_MODE}));
    const hs_common_virtio_features_t *hf = hs_common_virtio_device_host_features_get(&g.dev.base);
    for(uint32_t i=0;i<6;i++) HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,i));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_common_virtio_crypto_deinit(&g.dev);
    hs_crypto_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t bad = hs_vt_features({HS_COMMON_VIRTIO_CRYPTO_F_HASH_STATELESS_MODE});
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE|HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    for(uint32_t i=0;i<4;i++) (void)hs_common_virtio_device_driver_features_write(&g.dev.base,i,bad.word[i]);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE|HS_COMMON_VIRTIO_STATUS_DRIVER|HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
