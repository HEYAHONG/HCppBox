#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    hs_sound_test_prepare(&g);
    g.backend.control_count=0;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,VIRTIO_SND_F_CTLS));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,HS_COMMON_VIRTIO_F_SUSPEND));
    uint8_t b[4]; HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,12,b,4,false)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0]==0);
    hs_common_virtio_sound_deinit(&g.dev);
    hs_sound_test_prepare(&g);
    g.backend.ctl_read=NULL;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,VIRTIO_SND_F_CTLS));
    hs_common_virtio_sound_deinit(&g.dev);
    hs_sound_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    return true;
}
int main(void){ return run()?0:1; }
