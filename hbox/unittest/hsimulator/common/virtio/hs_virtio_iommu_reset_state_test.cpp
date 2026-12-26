#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    HS_VIRTIO_TEST_CHECK(hs_iommu_test_start(&g,{0,1,2,4,5,6}));
    HS_VIRTIO_TEST_CHECK(hs_iommu_attach(&g,1,5,0)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_iommu_map(&g,1,0x1000,0x1fff,0x2000,3)==VIRTIO_IOMMU_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_reset>=1);
    HS_VIRTIO_TEST_CHECK(g.dev.domains[0].used==0);
    hs_common_virtio_iommu_deinit(&g.dev);
    hs_iommu_test_prepare(&g);
    g.backend.caps.page_size_mask=0;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
