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
    uint8_t inb[4]={1,2,3,4};
    g.mock.pending_next=1; g.mock.ioctl_out_len_override=4;
    memset(g.env.mem.buf+HS_MEDIA_TEST_REQ,0,16); hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ,VIRTIO_MEDIA_CMD_IOCTL);
    hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ+8,sid); hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ+12,MEDIA_VIDIOC_STREAMON);
    memcpy(g.env.mem.buf+HS_MEDIA_TEST_REQ+16,inb,4);
    hs_m5_publish_desc(&g.q[0],&g.env,HS_MEDIA_TEST_REQ,20,HS_MEDIA_TEST_RESP,8);
    hs_vt_notify(&g.dev.base,0);
    uint64_t tok=g.mock.last_token; void *ctx=g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(ctx==(void*)&g.dev.cmd);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.sessions[0].state==0 && g.mock.calls_reset>=1 && g.dev.events_count==0);
    HS_VIRTIO_TEST_CHECK(g.dev.config.card[0]=='v');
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
