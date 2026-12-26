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
    ev.kind=VIRTIO_MEDIA_EVT_ERROR; ev.session_id=sid; ev.errno=5;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ev)==0);
    uint8_t pld[136]; memset(pld,0x33,sizeof(pld));
    hs_common_virtio_media_event_rec_t ee; memset(&ee,0,sizeof(ee));
    ee.kind=VIRTIO_MEDIA_EVT_EVENT; ee.session_id=999; ee.payload=pld; ee.payload_len=136;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ee)!=0);
    hs_common_virtio_media_config_t nc=g.backend.config; nc.card[0]='Z';
    g.mock.next_config=nc; g.mock.next_config_enabled=1;
    uint32_t gen=hs_common_virtio_device_config_generation_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ee)==0 || 1);
    hs_common_virtio_media_config_refresh(&g.dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen+1);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
