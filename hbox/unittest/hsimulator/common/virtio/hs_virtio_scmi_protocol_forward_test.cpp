#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{}));
    uint32_t hdr=hs_scmi_make_hdr(0xab,0,0x7e,0x2a5,0);
    uint8_t params[8]={9,8,7,6,5,4,3,2};
    g.mock.out_status_value=0; g.mock.out_len_value=4;
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,params,8,64)==12);
    HS_VIRTIO_TEST_CHECK(g.mock.last_in_hdr==hdr);
    HS_VIRTIO_TEST_CHECK(memcmp(g.mock.last_in_params,params,8)==0);
    uint32_t rh=hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP);
    HS_VIRTIO_TEST_CHECK(((rh>>10)&0xff)==0x7e && ((rh>>18)&0x3ff)==0x2a5);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SCMI_TEST_RESP+8)==0x10);
    /* max params */
    g.mock.out_len_value=0;
    uint8_t big[252]; memset(big,0x5a,sizeof(big));
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,big,252,64)==8);
    HS_VIRTIO_TEST_CHECK(g.mock.last_in_len==252);
    /* oversized params */
    uint8_t tool[253]; memset(tool,0,sizeof(tool));
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_dispatch(&g,hdr,tool,253,64)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SCMI_TEST_RESP+4)==(uint32_t)SCMI_ERR_PARAMS);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
