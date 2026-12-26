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
    uint8_t payload[600]; memset(payload,0x22,sizeof(payload));
    uint32_t type=9,memory=2,length=1; memcpy(payload+4,&type,4); memcpy(payload+60,&memory,4); memcpy(payload+72,&length,4);
    uint64_t ptr=0x1234; memcpy(payload+64,&ptr,8);
    uint64_t upt=0x9999; memcpy(payload+88+8,&upt,8);
    hs_common_virtio_media_event_rec_t ev; memset(&ev,0,sizeof(ev));
    ev.kind=VIRTIO_MEDIA_EVT_DQBUF; ev.session_id=sid; ev.payload=payload; ev.payload_len=600;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ev)==0);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_MEDIA_TEST_DATA,607);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[1],&g.env)==0);
    hs_vt_mmio_queue_reset(&g.dev.mmio,1);
    hs_m5_q_init(&g.q[1],&g.dev.base,&g.env,1,8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ev)==0);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_MEDIA_TEST_DATA,608);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[1],&g.env)==608);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_DATA+8+64)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_DATA+8+88+8)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_MEDIA_TEST_DATA+8+88+64)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_DATA+8+88+64)==0);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
