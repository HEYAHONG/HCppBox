#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,VIRTIO_SND_R_CTL_INFO);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,1);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,96);
    hs_sound_test_publish_ctrl(&g,16,4+96);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==100);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+4)==0x41);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+8)==2);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SOUND_TEST_RESP+28)== 'V');
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+4+72)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+4+80)==1);
    hs_common_virtio_sound_deinit(&g.dev);
    hs_sound_test_prepare(&g);
    g.backend.controls[0].role=1;
    hs_vt_env_init(&g.env);
    HS_VT_ENV_RUNTIME_INIT(g.rt,g.env,HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_init(&g.dev,&g.backend,&g.rt)==HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
