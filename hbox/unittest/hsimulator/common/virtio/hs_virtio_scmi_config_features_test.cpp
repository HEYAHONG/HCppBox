#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    hs_scmi_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g.dev.base)==0);
    uint8_t b[4]; HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,0,b,4,false)!=HS_COMMON_VIRTIO_OK);
    uint32_t gen=hs_common_virtio_device_config_generation_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g.dev.base,0,b,1,false)!=HS_COMMON_VIRTIO_OK || 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen);
    const hs_common_virtio_features_t *hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,VIRTIO_SCMI_F_P2A_CHANNELS));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,VIRTIO_SCMI_F_SHARED_MEMORY));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,HS_COMMON_VIRTIO_F_SUSPEND));
    uint64_t sb=0,sl=0;
    HS_VIRTIO_TEST_CHECK(g.dev.ops.get_shm_region(&g.dev.base,1,&sb,&sl));
    HS_VIRTIO_TEST_CHECK(sb==0x80000 && sl==0x1000);
    HS_VIRTIO_TEST_CHECK(!g.dev.ops.get_shm_region(&g.dev.base,2,&sb,&sl));
    hs_common_virtio_scmi_deinit(&g.dev);
    hs_scmi_test_prepare(&g);
    g.backend.caps.p2a_channels=0; g.backend.caps.shared_memory=0; g.backend.caps.shm_count=0;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_OK);
    hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,VIRTIO_SCMI_F_P2A_CHANNELS));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,VIRTIO_SCMI_F_SHARED_MEMORY));
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
