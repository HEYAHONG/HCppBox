#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    hs_common_virtio_iommu_fault_rec_t f; memset(&f,0,sizeof(f));
    f.reason=VIRTIO_IOMMU_FAULT_R_MAPPING; f.flags=VIRTIO_IOMMU_FAULT_F_READ; f.endpoint=5; f.address=0x1234;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_fault_push(&g.dev,&f)==0);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_IOMMU_TEST_RESP,24);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[1],&g.env)==24);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_IOMMU_TEST_RESP)==VIRTIO_IOMMU_FAULT_R_MAPPING);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_IOMMU_TEST_RESP+4)==(VIRTIO_IOMMU_FAULT_F_READ|VIRTIO_IOMMU_FAULT_F_ADDRESS));
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_IOMMU_TEST_RESP+8)==5);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_IOMMU_TEST_RESP+16)==0x1234);
    f.reason=9;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_fault_push(&g.dev,&f)!=0);
    f.reason=0; f.flags=0x4;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_fault_push(&g.dev,&f)!=0);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
