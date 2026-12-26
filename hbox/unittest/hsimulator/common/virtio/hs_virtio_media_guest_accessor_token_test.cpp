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
    g.mock.pending_next=1;
    memset(g.env.mem.buf+HS_MEDIA_TEST_REQ,0,16);
    hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ, VIRTIO_MEDIA_CMD_OPEN);
    hs_m5_publish_desc(&g.q[0],&g.env,HS_MEDIA_TEST_REQ,8,HS_MEDIA_TEST_RESP,16);
    hs_vt_notify(&g.dev.base,0);
    uint64_t tok=g.mock.last_token; void *ctx=g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(tok!=0 && ctx==(void*)&g.dev.cmd);
    uint8_t buf[4]={0}; memset(buf,0,sizeof(buf));
    uint8_t wbuf[4]={1,2,3,4};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_guest_write_locked(&g.dev,tok,ctx,HS_MEDIA_TEST_DATA,wbuf,4)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_guest_read_locked(&g.dev,tok,ctx,HS_MEDIA_TEST_DATA,buf,4)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(memcmp(buf,wbuf,4)==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_guest_read_locked(&g.dev,tok,ctx,HS_MEDIA_TEST_DATA,buf,4)==HS_COMMON_VIRTIO_ERR_STATE);
    g.mock.pending_valid=1; g.mock.pending_token=tok; g.mock.pending_ctx=ctx; g.mock.completion_status=0;
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(!g.dev.cmd.active);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
