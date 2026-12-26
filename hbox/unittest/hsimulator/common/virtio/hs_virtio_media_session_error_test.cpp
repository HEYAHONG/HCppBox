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
    hs_common_virtio_media_event_rec_t ev; memset(&ev,0,sizeof(ev));
    ev.kind=VIRTIO_MEDIA_EVT_ERROR; ev.session_id=sid; ev.errno=HS_COMMON_VIRTIO_MEDIA_EIO;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ev)==0);
    HS_VIRTIO_TEST_CHECK(g.dev.sessions[0].state==2 && g.dev.sessions[0].err_errno==5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ev)!=0);
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,91,NULL,0,8)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==5);
    HS_VIRTIO_TEST_CHECK(hs_media_test_close(&g,sid)==0);
    HS_VIRTIO_TEST_CHECK(hs_media_test_open(&g)==sid);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
