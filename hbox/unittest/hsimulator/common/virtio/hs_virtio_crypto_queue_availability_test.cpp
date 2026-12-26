#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    hs_crypto_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base, 2) == 0x100);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g.dev.base, 0) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g.dev.base, 2) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g.dev.base, 3) == 0);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
