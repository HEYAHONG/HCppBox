#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,5,0)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x1000,0x1fff,0x2000,3)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x3000,0x3fff,0x4000,3)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_iommu_unmap(&g,1,0x1800,0x2fff)==VIRTIO_IOMMU_S_RANGE);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_unmap==0);
    HS_VIRTIO_TEST_CHECK(hs_iommu_unmap(&g,1,0x1000,0x1fff)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_unmap==1 && g.mock.unmap_calls_for_range==1);
    HS_VIRTIO_TEST_CHECK(hs_iommu_unmap(&g,1,0x5000,0x5fff)==VIRTIO_IOMMU_S_OK);
    hs_iommu_build_unmap(&g,1,0x3000,0x3fff,1);
    HS_VIRTIO_TEST_CHECK(hs_iommu_tail_dispatch(&g,28)==VIRTIO_IOMMU_S_INVAL);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
