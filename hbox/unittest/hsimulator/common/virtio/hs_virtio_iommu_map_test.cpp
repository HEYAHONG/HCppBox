#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,5,0)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x1000,0x2fff,0x2000,3)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_map==1);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x2000,0x3fff,0x4000,3)==VIRTIO_IOMMU_S_INVAL);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x2000,0x2fff,0x2000,8)==VIRTIO_IOMMU_S_INVAL);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x2001,0x2fff,0x2000,3)==VIRTIO_IOMMU_S_RANGE);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,7,0x3000,0x3fff,0x3000,3)==VIRTIO_IOMMU_S_NOENT);
    hs_iommu_build_map(&g,1,0x3000,0x3fff,0x3000,3);
    g.mock.pending_next=1;
    hs_iommu_submit(&g,36,4,true);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_IOMMU_TEST_RESP)==VIRTIO_IOMMU_S_OK);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
