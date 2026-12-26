#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS,HS_COMMON_VIRTIO_F_RING_RESET}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,16);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,0);
    hs_m5_publish_desc(&g.q[2],&g.env,HS_SOUND_TEST_REQ,12,HS_SOUND_TEST_RESP,8);
    hs_vt_notify(&g.dev.base,2);
    HS_VIRTIO_TEST_CHECK(g.dev.tx_slots[0].active==1);
    uint32_t used=hs_m5_used_idx(&g.q[2],&g.env);
    hs_vt_mmio_queue_reset(&g.dev.mmio,2);
    HS_VIRTIO_TEST_CHECK(g.dev.tx_slots[0].active==0);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state==2);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[2],&g.env)==used);
    hs_common_virtio_sound_event_rec_t ev; memset(&ev,0,sizeof(ev)); ev.type=VIRTIO_SND_EVT_JACK_CONNECTED; ev.arg0=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_event_push(&g.dev,&ev)==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    HS_VIRTIO_TEST_CHECK(g.dev.events_count==0);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
