#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    hs_sound_test_start_stream(&g,0);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state==3);
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,24);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+4,0);
    hs_sound_test_publish_ctrl(&g,24,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_BAD_MSG);
    HS_VIRTIO_TEST_CHECK(hs_sound_test_ctrl_simple(&g,VIRTIO_SND_R_PCM_STOP,4,0)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state==4);
    HS_VIRTIO_TEST_CHECK(hs_sound_test_ctrl_simple(&g,VIRTIO_SND_R_PCM_RELEASE,4,0)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state==5 && g.mock.calls_release>=1);
    /* invalid params */
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,24);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,4096);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,1000);
    hs_sound_test_publish_ctrl(&g,24,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_BAD_MSG);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
