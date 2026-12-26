#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    hs_scmi_test_prepare(&g);
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base,0)==1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base,1)==0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g.dev.base,1)==0);
    hs_common_virtio_features_t guest=hs_vt_features({VIRTIO_SCMI_F_P2A_CHANNELS});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g.dev.base,&guest)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base,1)==2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g.dev.base,1)==8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base,1)==0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g.dev.base,0)==1);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
