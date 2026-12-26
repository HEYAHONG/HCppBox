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
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_completions==0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==0);
    g.mock.events_pending=1; memset(&g.mock.next_event,0,sizeof(g.mock.next_event));
    g.mock.next_event.kind=VIRTIO_MEDIA_EVT_ERROR; g.mock.next_event.session_id=sid; g.mock.next_event.errno=5;
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_MEDIA_TEST_DATA,8);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    hs_m5_q_init(&g.q[1],&g.dev.base,&g.env,1,8);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_MEDIA_TEST_DATA,16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events==1);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[1],&g.env)==16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_DATA)==VIRTIO_MEDIA_EVT_ERROR);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
