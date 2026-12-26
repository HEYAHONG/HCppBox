#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,VIRTIO_SND_R_JACK_REMAP);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+4,0);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,1);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,2);
    hs_sound_test_publish_ctrl(&g,16,4);
    g.mock.pending_next=1;
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.pending==1);
    uint64_t tok=g.mock.last_token; void *ctx=g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel>=1 && g.mock.last_token==tok && g.mock.last_ctx==ctx);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state==0 && g.mock.calls_reset==1);
    HS_VIRTIO_TEST_CHECK(g.dev.jacks[0].connected==0 && g.dev.events_count==0);
    g.mock.pending_valid=1; g.mock.pending_token=tok; g.mock.pending_ctx=ctx; g.mock.completion_status=0;
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0],&g.env)==0);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
