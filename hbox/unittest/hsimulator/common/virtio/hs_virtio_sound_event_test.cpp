#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    hs_common_virtio_sound_event_rec_t ev; memset(&ev,0,sizeof(ev));
    ev.type=VIRTIO_SND_EVT_PCM_PERIOD_ELAPSED; ev.arg0=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_event_push(&g.dev,&ev)!=0);
    ev.type=VIRTIO_SND_EVT_CTL_NOTIFY; ev.arg0=0; ev.arg1=7;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_event_push(&g.dev,&ev)==0);
    ev.type=VIRTIO_SND_EVT_JACK_CONNECTED; ev.arg0=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_event_push(&g.dev,&ev)==0);
    HS_VIRTIO_TEST_CHECK(g.dev.events_count==2);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_SOUND_TEST_DATA,8);
    hs_vt_notify(&g.dev.base,1);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[1],&g.env)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_DATA)==VIRTIO_SND_EVT_CTL_NOTIFY);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd16(&g.env,HS_SOUND_TEST_DATA+4)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd16(&g.env,HS_SOUND_TEST_DATA+6)==7);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
