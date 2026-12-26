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
    uint8_t inb[80]; memset(inb,0,sizeof(inb));
    uint32_t fd=0x11223344; memcpy(inb+16,&fd,4);
    for(uint32_t i=0;i<16;i++) inb[64+i]=(uint8_t)i;
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,MEDIA_VIDIOC_EXPBUF,inb,80,80)==8+80);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP+8+16)==fd);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_MEDIA_TEST_RESP+8+64)==0xcc);
    uint8_t payload[600]; memset(payload,0x11,sizeof(payload));
    uint32_t type=1,memory=4; memcpy(payload+4,&type,4); memcpy(payload+60,&memory,4);
    uint32_t dfd=0x55667788; memcpy(payload+64,&dfd,4);
    hs_common_virtio_media_event_rec_t ev; memset(&ev,0,sizeof(ev));
    ev.kind=VIRTIO_MEDIA_EVT_DQBUF; ev.session_id=sid; ev.payload=payload; ev.payload_len=600;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_event_push(&g.dev,&ev)==0);
    hs_m5_publish_desc(&g.q[1],&g.env,0,0,HS_MEDIA_TEST_DATA,608);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_DATA+8+64)==dfd);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_MEDIA_TEST_DATA+8+88)==0);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
