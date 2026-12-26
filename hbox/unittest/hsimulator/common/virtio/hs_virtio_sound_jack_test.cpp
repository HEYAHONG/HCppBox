#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ, VIRTIO_SND_R_JACK_REMAP);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+4,0);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,0x22);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,0x33);
    hs_sound_test_publish_ctrl(&g,16,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_remap==1 && g.mock.last_assoc==0x22 && g.dev.jacks[0].association==0x22);
    hs_common_virtio_sound_event_rec_t ev; memset(&ev,0,sizeof(ev));
    ev.type=VIRTIO_SND_EVT_JACK_CONNECTED; ev.arg0=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_event_push(&g.dev,&ev)==0);
    HS_VIRTIO_TEST_CHECK(g.dev.jacks[0].connected==1);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+4,5);
    hs_sound_test_publish_ctrl(&g,16,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_BAD_MSG);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
