#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    hs_crypto_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_OK);
    uint8_t b[4]; uint32_t v=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g.dev.base) == 56);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 0, b, 4, false) == HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 4, b, 4, false) == HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 8, b, 4, false) == HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v == 0x1f);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 48, b, 4, false) == HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v == 2048);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g.dev.base);
    hs_common_virtio_crypto_set_hw_ready(&g.dev, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen+1);
    HS_VIRTIO_TEST_CHECK(g.dev.hw_ready == 0);
    hs_common_virtio_crypto_set_hw_ready(&g.dev, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen+1);
    hs_common_virtio_crypto_deinit(&g.dev);
    /* invalid algorithm bit */
    hs_crypto_test_prepare(&g);
    g.backend.caps.cipher_algo_l |= 1u;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
