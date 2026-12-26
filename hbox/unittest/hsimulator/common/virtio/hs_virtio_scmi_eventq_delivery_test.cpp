#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{VIRTIO_SCMI_F_P2A_CHANNELS}));
    uint8_t payload[4]={1,2,3,4};
    hs_common_virtio_scmi_p2a_msg_t msg; memset(&msg,0,sizeof(msg));
    msg.kind=1; msg.hdr=hs_scmi_make_hdr(2,3,0x11,5,0); msg.payload=payload; msg.payload_len=2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&msg)==0);
    hs_scmi_event_buffer(&g,HS_SCMI_TEST_DATA,16);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[1],&g.env)==6);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_DATA)==msg.hdr);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SCMI_TEST_DATA+4)==1);
    /* delayed error truncation */
    uint8_t dp[8]={0xff,0xff,0xff,0xff,0xaa,0xbb,0xcc,0xdd};
    memset(&msg,0,sizeof(msg)); msg.kind=2; msg.hdr=hs_scmi_make_hdr(3,2,0x10,7,0);
    msg.payload=dp; msg.payload_len=8;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&msg)==0);
    hs_scmi_event_buffer(&g,HS_SCMI_TEST_DATA+32,32);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[1],&g.env)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_DATA+32)==msg.hdr);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_DATA+36)==0xffffffffu);
    /* too small buffer not consumed */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&msg)==0);
    hs_scmi_event_buffer(&g,HS_SCMI_TEST_DATA+64,4);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[1],&g.env)==2);
    HS_VIRTIO_TEST_CHECK(g.dev.ring_count==1);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
