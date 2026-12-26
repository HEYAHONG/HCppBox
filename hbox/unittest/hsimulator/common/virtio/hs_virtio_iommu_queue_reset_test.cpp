#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6,HS_COMMON_VIRTIO_F_RING_RESET}));
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,5,0)==VIRTIO_IOMMU_S_OK);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_IOMMU_TEST_RESP,24);
    hs_common_virtio_iommu_fault_rec_t f; memset(&f,0,sizeof(f)); f.endpoint=5;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_fault_push(&g.dev,&f)==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    HS_VIRTIO_TEST_CHECK(g.dev.fault_count==0);
    g.mock.pending_next=1;
    hs_iommu_build_attach(&g,1,6,0,0);
    hs_iommu_submit(&g,20,4,true);
    uint64_t tok=g.mock.last_token;
    hs_vt_mmio_queue_reset(&g.dev.mmio,0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel>=1 && g.mock.last_token==tok);
    HS_VIRTIO_TEST_CHECK(g.dev.domains[0].used==1);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
