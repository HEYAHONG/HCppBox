#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    hs_iommu_build_attach(&g,1,5,0,0);
    hs_iommu_submit(&g,20,4,false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0],&g.env)==1);
    hs_common_virtio_iommu_fault_rec_t f; memset(&f,0,sizeof(f)); f.endpoint=5;
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended=1;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_fault_push(&g.dev,&f)==0);
    HS_VIRTIO_TEST_CHECK(g.dev.fault_count==1);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_IOMMU_TEST_RESP,24);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.fault_count==1);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended=0;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,HS_COMMON_VIRTIO_STATUS_DRIVER_OK)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.fault_count==0);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
