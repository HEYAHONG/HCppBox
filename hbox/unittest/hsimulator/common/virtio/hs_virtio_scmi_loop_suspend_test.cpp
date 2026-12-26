#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{VIRTIO_SCMI_F_P2A_CHANNELS}));
    uint32_t hdr=hs_scmi_make_hdr(1,0,0x10,0,0);
    g.mock.out_status_value=0; g.mock.out_len_value=0;
    hs_scmi_build_req(&g,hdr,NULL,0);
    hs_scmi_test_submit(&g,0,32,false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==8);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended=1;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    uint8_t payload[4]={0};
    hs_common_virtio_scmi_p2a_msg_t msg; memset(&msg,0,sizeof(msg));
    msg.kind=1; msg.hdr=hs_scmi_make_hdr(1,3,0,0,0); msg.payload=payload; msg.payload_len=1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_event_push(&g.dev,&msg)==0);
    HS_VIRTIO_TEST_CHECK(g.dev.ring_count==1);
    hs_scmi_event_buffer(&g,HS_SCMI_TEST_DATA,32);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.ring_count==1 && hs_m5_used_idx(&g.q[1],&g.env)==0);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended=0;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,HS_COMMON_VIRTIO_STATUS_DRIVER_OK)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.ring_count==0 && hs_m5_used_len(&g.q[1],&g.env)==5);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
