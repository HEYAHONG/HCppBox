#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    hs_gpu_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_OK);
    uint8_t v[4] = {0,0,0,0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g.dev.base) == 20);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 8, v, 4, false) == HS_COMMON_VIRTIO_OK);
    uint32_t val = v[0] | ((uint32_t)v[1]<<8) | ((uint32_t)v[2]<<16) | ((uint32_t)v[3]<<24);
    HS_VIRTIO_TEST_CHECK(val == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 12, v, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v[0] == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 16, v, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v[0] == 0 && v[1] == 0x10 && v[2] == 0 && v[3] == 0);
    uint8_t one = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 8, &one, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(one == 2);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g.dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    uint32_t g0 = hs_common_virtio_device_config_generation_get(&g.dev.base);
    hs_common_virtio_gpu_event_display_set(&g.dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == g0 + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 0, v, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v[0] == 1);
    uint8_t clr[4] = {1,0,0,1};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g.dev.base, 4, clr, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 0, v, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v[0] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == g0 + 2);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g.dev.base);
    hs_common_virtio_gpu_event_display_set(&g.dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(g.dev.deferred_display_event == 1);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.pending_events == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen + 1);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
