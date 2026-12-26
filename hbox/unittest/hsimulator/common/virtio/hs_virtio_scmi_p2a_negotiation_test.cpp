#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{}));
    uint8_t payload[4]={0,0,0,0};
    hs_common_virtio_scmi_p2a_msg_t msg; memset(&msg,0,sizeof(msg));
    msg.kind=1; msg.hdr=hs_scmi_make_hdr(1,3,0x10,0,0); msg.payload=payload; msg.payload_len=4;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&msg)!=0);
    uint32_t hdr=hs_scmi_make_hdr(3,0,0x10,0,0);
    g.mock.wants_delayed_value=1; g.mock.out_status_value=0; g.mock.out_len_value=4;
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,NULL,0,32)==8);
    HS_VIRTIO_TEST_CHECK(g.mock.p2a_seen==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==(uint32_t)SCMI_ERR_SUPPORT);
    hs_common_virtio_scmi_deinit(&g.dev);
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{VIRTIO_SCMI_F_P2A_CHANNELS}));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&msg)==0);
    g.mock.wants_delayed_value=1;
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,NULL,0,32)==8);
    HS_VIRTIO_TEST_CHECK(g.mock.p2a_seen==1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==0);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
