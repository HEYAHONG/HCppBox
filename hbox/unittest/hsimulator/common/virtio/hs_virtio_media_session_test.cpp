#include "hs_virtio_media_test_common.h"
#ifdef errno
#pragma push_macro("errno")
#undef errno
#define HS_MEDIA_TEST_ERRNO_PUSH 1
#endif
static hs_media_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_media_test_start(&g,{}));
    uint32_t sid=hs_media_test_open(&g);
    HS_VIRTIO_TEST_CHECK(sid!=0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_open==1);
    HS_VIRTIO_TEST_CHECK(hs_media_test_close(&g,sid)==0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_close==1 && g.dev.sessions[0].state==0);
    uint32_t sid2=hs_media_test_open(&g);
    HS_VIRTIO_TEST_CHECK(sid2==sid);
    hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ, VIRTIO_MEDIA_CMD_CLOSE);
    hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ+8,sid2);
    g.mock.pending_next=1;
    hs_m5_publish_desc(&g.q[0],&g.env,HS_MEDIA_TEST_REQ,16,HS_MEDIA_TEST_RESP,8);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(g.dev.cmd.pending==1 && g.dev.sessions[0].state==1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.sessions[0].state==0);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
