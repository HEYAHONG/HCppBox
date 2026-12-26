#include "hs_virtio_media_test_common.h"
#ifdef errno
#pragma push_macro("errno")
#undef errno
#define HS_MEDIA_TEST_ERRNO_PUSH 1
#endif
static hs_media_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_media_test_start(&g,{HS_COMMON_VIRTIO_F_RING_RESET}));
    uint32_t sid=hs_media_test_open(&g);
    HS_VIRTIO_TEST_CHECK(sid!=0);
    HS_VIRTIO_TEST_CHECK(hs_media_test_mmap(&g,sid,0,0)==24);
    hs_media_test_munmap(&g,0x1000);
    HS_VIRTIO_TEST_CHECK(hs_media_test_mmap(&g,sid,0,1)==24);
    g.mock.pending_next=1;
    memset(g.env.mem.buf+HS_MEDIA_TEST_REQ,0,16);
    hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ, VIRTIO_MEDIA_CMD_MUNMAP);
    hs_m5_mem_wr64(&g.env,HS_MEDIA_TEST_REQ+8,0x1000);
    hs_m5_publish_desc(&g.q[0],&g.env,HS_MEDIA_TEST_REQ,16,HS_MEDIA_TEST_RESP,8);
    hs_vt_notify(&g.dev.base,0);
    uint64_t tok=g.mock.last_token;
    g.dev.cmd.ioctl_in[0]=0xaa;
    g.dev.cmd.ioctl_out[0]=0xbb;
    hs_vt_mmio_queue_reset(&g.dev.mmio,0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel>=1 && g.mock.last_token==tok);
    HS_VIRTIO_TEST_CHECK(g.dev.cmd.ioctl_in[0]==0 && g.dev.cmd.ioctl_out[0]==0);
    HS_VIRTIO_TEST_CHECK(g.dev.cmd.ioctl_in_len==0 && g.dev.cmd.ioctl_out_len==0);
    HS_VIRTIO_TEST_CHECK(g.dev.mappings[0].used==1 && g.dev.sessions[0].state==1);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
