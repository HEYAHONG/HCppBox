#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    g.mock.pending_next=1;
    hs_iommu_build_attach(&g,1,5,0,0);
    hs_iommu_submit(&g,20,4,true);
    uint64_t tok=g.mock.last_token; void *ctx=g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(tok!=0 && ctx==(void*)&g.dev.request);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0],&g.env)==0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_IOMMU_TEST_RESP)==VIRTIO_IOMMU_S_OK);
    hs_iommu_build_detach(&g,1,5);
    g.mock.pending_next=1;
    hs_iommu_submit(&g,20,4,true);
    tok=g.mock.last_token; ctx=g.mock.last_ctx;
    g.mock.pending_valid=1; g.mock.pending_token=tok; g.mock.pending_ctx=ctx; g.mock.completion_status=VIRTIO_IOMMU_S_OK;
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
