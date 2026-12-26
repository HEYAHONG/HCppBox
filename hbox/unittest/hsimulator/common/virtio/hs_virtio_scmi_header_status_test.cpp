#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{}));
    uint32_t bad=hs_scmi_make_hdr(5,2,0x11,0x33,0xf);
    hs_scmi_build_req(&g,bad,NULL,0);
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,bad,NULL,0,16)==8);
    HS_VIRTIO_TEST_CHECK((hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP)&0x300u)==0);
    HS_VIRTIO_TEST_CHECK((hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP)&0xf0000000u)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==(uint32_t)SCMI_ERR_PROTOCOL);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cmd==0);
    uint32_t hdr=hs_scmi_make_hdr(9,0,0x14,0x2a,0x3);
    g.mock.out_hdr_valid_value=1; g.mock.out_hdr_value=hs_scmi_make_hdr(7,1,0x15,0x1aa,0xe);
    g.mock.out_status_value=-8; g.mock.out_len_value=0;
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,NULL,0,32)==8);
    uint32_t rh=hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP);
    HS_VIRTIO_TEST_CHECK((rh&0x300u)==0 && (rh&0xf0000000u)==0);
    HS_VIRTIO_TEST_CHECK(((rh>>10)&0xff)==0x15 && ((rh>>18)&0x3ff)==0x1aa);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==(uint32_t)-8);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
