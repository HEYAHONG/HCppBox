#include "hs_virtio_media_test_common.h"
#ifdef errno
#pragma push_macro("errno")
#undef errno
#define HS_MEDIA_TEST_ERRNO_PUSH 1
#endif
static hs_media_test_ctx_t g;
static bool run(void)
{
    hs_media_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    HS_VIRTIO_TEST_CHECK(hs_media_test_start(&g,{}));
    const hs_common_virtio_features_t *hf=hs_common_virtio_device_host_features_get(&g.dev.base);
    for(uint32_t i=0;i<6;i++) HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,i));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf,HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf,HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base,0)==1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base,1)==2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g.dev.base,0)==8);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
