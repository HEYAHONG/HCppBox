#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{VIRTIO_SCMI_F_P2A_CHANNELS,HS_COMMON_VIRTIO_F_RING_RESET}));
    uint8_t payload[4]={0};
    hs_common_virtio_scmi_p2a_msg_t msg; memset(&msg,0,sizeof(msg));
    msg.kind=1; msg.hdr=hs_scmi_make_hdr(1,3,0,0,0); msg.payload=payload; msg.payload_len=1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&msg)==0);
    uint32_t hdr=hs_scmi_make_hdr(1,0,0x10,0,0);
    hs_scmi_build_req(&g,hdr,NULL,0);
    g.mock.pending_next=1;
    hs_scmi_test_submit(&g,0,16,true);
    uint64_t tok=g.mock.last_token;
    hs_vt_mmio_queue_reset(&g.dev.mmio,0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel>=1 && g.mock.last_token==tok);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0],&g.env)==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    HS_VIRTIO_TEST_CHECK(g.dev.ring_count==0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_feature_negotiated(&g.dev.base,VIRTIO_SCMI_F_P2A_CHANNELS));
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
