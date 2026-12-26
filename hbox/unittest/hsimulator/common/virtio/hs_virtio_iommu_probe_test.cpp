#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    g.mock.probe_prop_count=1;
    memset(&g.mock.probe_props[0],0,sizeof(g.mock.probe_props[0]));
    g.mock.probe_props[0].subtype=VIRTIO_IOMMU_RESV_MEM_T_RESERVED;
    g.mock.probe_props[0].start=0x1000;
    g.mock.probe_props[0].end=0x1fff;
    HS_VIRTIO_TEST_CHECK(hs_iommu_probe_dispatch(&g,5)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==68);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd16(&g.env,HS_IOMMU_TEST_RESP)==1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd16(&g.env,HS_IOMMU_TEST_RESP+2)==20);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_IOMMU_TEST_RESP+4)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_IOMMU_TEST_RESP+8)==0x1000);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_IOMMU_TEST_RESP+16)==0x1fff);
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,5,0)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x1000,0x1fff,0x2000,3)==VIRTIO_IOMMU_S_INVAL);
    g.mock.endpoint_exists_mode=0;
    hs_iommu_build_probe(&g,6);
    HS_VIRTIO_TEST_CHECK(hs_iommu_probe_dispatch(&g,6)==VIRTIO_IOMMU_S_NOENT);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
