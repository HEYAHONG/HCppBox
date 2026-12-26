#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS,HS_COMMON_VIRTIO_F_RING_RESET}));
    g.mock.events_pending=1; memset(&g.mock.next_event,0,sizeof(g.mock.next_event));
    g.mock.next_event.type=VIRTIO_SND_EVT_JACK_CONNECTED; g.mock.next_event.arg0=0;
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_SOUND_TEST_DATA,4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    hs_m5_q_init(&g.q[1],&g.dev.base,&g.env,1,8);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_SOUND_TEST_DATA,8);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==1);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_completions==0);
    HS_VIRTIO_TEST_CHECK(g.dev.jacks[0].connected==1);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
