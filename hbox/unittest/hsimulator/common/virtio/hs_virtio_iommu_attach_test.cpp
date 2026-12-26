#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,5,0)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_attach==1 && g.mock.last_domain==1 && g.mock.last_endpoint==5);
    hs_iommu_build_attach(&g,1,5,0,1);
    HS_VIRTIO_TEST_CHECK(hs_iommu_tail_dispatch(&g,20)==VIRTIO_IOMMU_S_INVAL);
    hs_iommu_build_attach(&g,1,5,0x8,0);
    HS_VIRTIO_TEST_CHECK(hs_iommu_tail_dispatch(&g,20)==VIRTIO_IOMMU_S_INVAL);
    g.mock.endpoint_exists_mode=0;
    hs_iommu_build_attach(&g,1,6,0,0);
    HS_VIRTIO_TEST_CHECK(hs_iommu_tail_dispatch(&g,20)==VIRTIO_IOMMU_S_NOENT);
    g.mock.endpoint_exists_mode=1;
    g.mock.pending_next=1;
    hs_iommu_build_attach(&g,1,6,0,0);
    hs_iommu_submit(&g,20,4,true);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0],&g.env)==4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==4);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_IOMMU_TEST_RESP)==VIRTIO_IOMMU_S_OK);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
