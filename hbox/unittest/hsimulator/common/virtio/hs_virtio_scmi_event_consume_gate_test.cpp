#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{VIRTIO_SCMI_F_P2A_CHANNELS}));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_completions==0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==0);
    g.mock.events_pending=1; memset(&g.mock.next_event,0,sizeof(g.mock.next_event));
    g.mock.next_event.kind=1; g.mock.next_event.hdr=hs_scmi_make_hdr(1,3,0,0,0);
    g.mock.next_event.payload_len=2; g.mock.event_payload[0]=0xaa; g.mock.event_payload[1]=0xbb;
    hs_scmi_event_buffer(&g,HS_SCMI_TEST_DATA,2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    hs_m5_q_init(&g.q[1],&g.dev.base,&g.env,1,8);
    hs_scmi_event_buffer(&g,HS_SCMI_TEST_DATA,16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==1);
    HS_VIRTIO_TEST_CHECK(g.dev.ring_count==0 && hs_m5_used_len(&g.q[1],&g.env)==6);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
