#include "hs_virtio_scmi_test_common.h"
static hs_scmi_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_scmi_test_start(&g,{}));
    uint32_t hdr=hs_scmi_make_hdr(4,0,0x10,0,0);
    g.mock.out_status_value=0; g.mock.out_len_value=2; g.mock.pending_next=1;
    hs_scmi_build_req(&g,hdr,NULL,0);
    hs_scmi_test_submit(&g,0,32,true);
    uint64_t tok=g.mock.last_token; void *ctx=g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==10);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SCMI_TEST_RESP+8)==0x10);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SCMI_TEST_RESP+9)==0x11);
    g.mock.pending_next=1;
    hs_scmi_build_req(&g,hdr,NULL,0);
    hs_scmi_test_submit(&g,0,32,true);
    tok=g.mock.last_token; ctx=g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel>=1 && g.mock.last_token==tok && g.mock.last_ctx==ctx);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_reset==1);
    g.mock.pending_valid=1; g.mock.pending_token=tok; g.mock.pending_ctx=ctx; g.mock.completion_status=0;
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!g.dev.cmd.active);
    hs_common_virtio_scmi_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
