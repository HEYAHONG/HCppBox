#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    hs_iommu_submit(&g,2,4,true);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==0);
    uint8_t *p=g.env.mem.buf+HS_IOMMU_TEST_REQ; memset(p,0,96); p[0]=9;
    hs_iommu_submit(&g,20,4,true); hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==0);
    p[0]=VIRTIO_IOMMU_T_ATTACH; hs_iommu_submit(&g,10,4,true); hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==0);
    p[0]=VIRTIO_IOMMU_T_ATTACH; hs_iommu_submit(&g,20,0,true); hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==0);
    p[0]=VIRTIO_IOMMU_T_UNMAP; memset(p+24,0,4);
    hs_iommu_submit(&g,28,4,true); hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_IOMMU_TEST_RESP)==VIRTIO_IOMMU_S_NOENT);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_IOMMU_TEST_RESP+1)==0);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
