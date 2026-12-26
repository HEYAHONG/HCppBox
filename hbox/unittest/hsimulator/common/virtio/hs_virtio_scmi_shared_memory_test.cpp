#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    hs_scmi_test_prepare(&g);
    g.backend.caps.shm_count=2;
    g.backend.caps.shm[1].shmid=0x80; g.backend.caps.shm[1].base=0x90000; g.backend.caps.shm[1].size=0x200;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_OK);
    uint64_t b=0,l=0;
    HS_VIRTIO_TEST_CHECK(g.dev.ops.get_shm_region(&g.dev,&g.dev.base,0x80,&b,&l));
    HS_VIRTIO_TEST_CHECK(b==0x90000 && l==0x200);
    HS_VIRTIO_TEST_CHECK(!g.dev.ops.get_shm_region(&g.dev,&g.dev.base,4,&b,&l));
    hs_common_virtio_scmi_deinit(&g.dev);
    hs_scmi_test_prepare(&g);
    g.backend.caps.shm[0].shmid=4;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_scmi_test_prepare(&g);
    g.backend.caps.shm[0].size=0;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_scmi_test_prepare(&g);
    g.backend.caps.shared_memory=0;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
