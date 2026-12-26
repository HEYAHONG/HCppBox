#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{VIRTIO_SCMI_F_P2A_CHANNELS}));
    hs_common_virtio_scmi_p2a_msg_t m; memset(&m,0,sizeof(m)); uint8_t p[4]={0};
    m.kind=9; m.hdr=hs_scmi_make_hdr(1,3,0,0,0); m.payload=p; m.payload_len=4;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&m)!=0);
    m.kind=1; m.hdr=hs_scmi_make_hdr(1,2,0,0,0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&m)!=0);
    m.hdr=hs_scmi_make_hdr(1,3,0,0,0); m.payload_len=300;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&m)!=0);
    m.kind=2; m.hdr=hs_scmi_make_hdr(1,2,0,0,0); m.payload_len=2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&m)!=0);
    m.kind=1; m.hdr=hs_scmi_make_hdr(1,3,0,0,0); m.payload_len=1;
    for(uint32_t i=0;i<16;i++) HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&m)==0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&m)!=0);
    HS_VIRTIO_TEST_CHECK(g.dev.notif_count==16 && g.dev.ring_count==16);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
