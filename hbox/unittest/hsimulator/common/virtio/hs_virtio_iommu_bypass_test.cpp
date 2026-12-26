#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    g.backend.caps.bypass=1;
    g.backend.caps.bypass_config=1;
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    const hs_common_virtio_features_t *hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,3));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,6));
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,5,VIRTIO_IOMMU_ATTACH_F_BYPASS)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x1000,0x1fff,0x2000,3)==VIRTIO_IOMMU_S_INVAL);
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,6,0)==VIRTIO_IOMMU_S_INVAL);
    hs_common_virtio_iommu_deinit(&g.dev);
    hs_iommu_test_prepare(&g);
    g.backend.caps.bypass=1; g.backend.caps.bypass_config=0;
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,3,4,5}));
    hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,3));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,6));
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
