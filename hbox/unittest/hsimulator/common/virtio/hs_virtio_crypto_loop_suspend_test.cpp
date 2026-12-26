#include "hs_virtio_crypto_test_common.h"
static hs_crypto_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_crypto_test_start(&g, {HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1}));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll == 0);
    /* suspend gating for ready update */
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g.dev.base);
    hs_common_virtio_crypto_set_hw_ready(&g.dev, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(g.dev.hw_ready == 1 && g.dev.hw_ready_pending_valid == 1);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.hw_ready == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll == 0);
    hs_common_virtio_crypto_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
