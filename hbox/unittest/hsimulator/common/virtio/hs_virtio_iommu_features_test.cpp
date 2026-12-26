#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    const hs_common_virtio_features_t *hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    for(uint32_t i=0;i<7;i++) if(i!=3) HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,i));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,3));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,HS_COMMON_VIRTIO_F_SUSPEND));
    hs_common_virtio_iommu_deinit(&g.dev);
    hs_iommu_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t both=hs_vt_features({3,6});
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE|HS_COMMON_VIRTIO_STATUS_DRIVER)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g.dev.base,0,both.word[0])==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE|HS_COMMON_VIRTIO_STATUS_DRIVER|HS_COMMON_VIRTIO_STATUS_FEATURES_OK)==HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_iommu_deinit(&g.dev);
    hs_iommu_test_prepare(&g);
    g.backend.caps.probe_size=3;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
