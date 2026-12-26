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
    hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ,99);
    HS_VIRTIO_TEST_CHECK(hs_media_test_dispatch_cmd(&g,99,8,16)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==22);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP+4)==0);
    HS_VIRTIO_TEST_CHECK(hs_media_test_dispatch_cmd(&g,VIRTIO_MEDIA_CMD_OPEN,4,16)==0);
    HS_VIRTIO_TEST_CHECK(hs_media_test_dispatch_cmd(&g,VIRTIO_MEDIA_CMD_OPEN,8,8)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==28);
    HS_VIRTIO_TEST_CHECK(hs_media_test_dispatch_cmd(&g,VIRTIO_MEDIA_CMD_CLOSE,16,8)==0);
    memset(g.env.mem.buf+HS_MEDIA_TEST_REQ,0,16); hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ,2); hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ+8,123);
    hs_m5_publish_desc(&g.q[0],&g.env,HS_MEDIA_TEST_REQ,16,HS_MEDIA_TEST_RESP,16);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==0);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
