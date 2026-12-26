#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6,HS_COMMON_VIRTIO_F_RING_RESET}));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll==0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_faults==0);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_IOMMU_TEST_RESP,16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_faults==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    hs_m5_q_init(&g.q[1],&g.dev.base,&g.env,1,8);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_IOMMU_TEST_RESP,24);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_faults==1);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll==0);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
