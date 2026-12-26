#include "hs_virtio_iommu_test_common.h"
static hs_iommu_test_ctx_t g;
static bool run(void)
{
    hs_iommu_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_OK);
    uint8_t b[8]; uint64_t v=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g.dev.base)==40);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,0,b,4,false)==HS_COMMON_VIRTIO_OK);
    uint32_t vl=0; memcpy(&vl,b,4); HS_VIRTIO_TEST_CHECK(vl==(uint32_t)g.backend.caps.page_size_mask);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,24,b,4,false)==HS_COMMON_VIRTIO_OK);
    uint32_t d0=0; memcpy(&d0,b,4); HS_VIRTIO_TEST_CHECK(d0==0);
    hs_common_virtio_features_t guest=hs_vt_features({0,1,2,4,5,6});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g.dev.base,&guest)==HS_COMMON_VIRTIO_OK);
    uint8_t one=1;
    uint32_t gen=hs_common_virtio_device_config_generation_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g.dev.base,36,&one,1,false)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.bypass==1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen+1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g.dev.base,36,&one,1,false)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen+1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.bypass==1);
    hs_common_virtio_iommu_system_reset(&g.dev);
    HS_VIRTIO_TEST_CHECK(g.dev.bypass==0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)>=gen+2);
    hs_common_virtio_iommu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
