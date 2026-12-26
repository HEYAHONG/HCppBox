#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    hs_gpu_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf = hs_common_virtio_device_host_features_get(&g.dev.base);
    for(uint32_t i = 0; i < 6u; i++) HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, i));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_common_virtio_features_t bad = hs_vt_features({HS_COMMON_VIRTIO_GPU_F_CONTEXT_INIT});
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE|HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    for(uint32_t i=0;i<4;i++) (void)hs_common_virtio_device_driver_features_write(&g.dev.base, i, bad.word[i]);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE|HS_COMMON_VIRTIO_STATUS_DRIVER|HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_gpu_deinit(&g.dev);
    hs_gpu_test_prepare(&g);
    g.backend.get_edid = NULL;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt, g.env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_init(&g.dev, &g.backend, &g.rt) == HS_COMMON_VIRTIO_OK);
    hf = hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_GPU_F_EDID));
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
