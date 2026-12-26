#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{}));
    uint32_t hdr=hs_scmi_make_hdr(5,0,0x10,0x12,0);
    g.mock.out_status_value=0; g.mock.out_len_value=4;
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,(const uint8_t*)"abcd",4,64)==12);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP)==hdr);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SCMI_TEST_RESP+8)==0x10);
    HS_VIRTIO_TEST_CHECK(g.mock.last_in_len==4 && g.mock.last_in_params[0]=='a');
    g.mock.out_status_value=-1; g.mock.out_len_value=4;
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,(const uint8_t*)"abcd",4,64)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==(uint32_t)-1);
    g.mock.out_status_value=0; g.mock.out_len_value=200;
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,NULL,0,16)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==(uint32_t)SCMI_ERR_PARAMS);
    /* short readable */
    hs_m5_publish_desc(&g.q[0],&g.env,HS_SCMI_TEST_REQ,2,HS_SCMI_TEST_RESP,16);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==0);
    /* short writable */
    hs_scmi_build_req(&g,hdr,NULL,0);
    hs_m5_publish_desc(&g.q[0],&g.env,HS_SCMI_TEST_REQ,4,HS_SCMI_TEST_RESP,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==0);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
