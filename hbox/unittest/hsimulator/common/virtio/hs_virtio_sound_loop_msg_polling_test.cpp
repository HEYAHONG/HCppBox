#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,24);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,4096);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,1024);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+16,1u<<VIRTIO_SND_PCM_F_MSG_POLLING);
    g.env.mem.buf[HS_SOUND_TEST_REQ+20]=2;
    g.env.mem.buf[HS_SOUND_TEST_REQ+21]=VIRTIO_SND_PCM_FMT_S16;
    g.env.mem.buf[HS_SOUND_TEST_REQ+22]=VIRTIO_SND_PCM_RATE_48000;
    hs_sound_test_publish_ctrl(&g,24,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_sound_test_ctrl_simple(&g,VIRTIO_SND_R_PCM_PREPARE,4,0)==VIRTIO_SND_S_OK);
    hs_sound_test_start_stream(&g,0);
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,64);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,0);
    hs_m5_publish_desc(&g.q[2],&g.env,HS_SOUND_TEST_REQ,12,HS_SOUND_TEST_RESP,8);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[2],&g.env)==0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[2],&g.env)==1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
