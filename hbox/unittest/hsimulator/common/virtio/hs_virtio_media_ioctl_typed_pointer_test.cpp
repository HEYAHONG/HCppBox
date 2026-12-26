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
    uint8_t inb[152]; memset(inb,0,sizeof(inb));
    uint32_t type=9,memory=2,length=1;
    memcpy(inb+4,&type,4); memcpy(inb+60,&memory,4); memcpy(inb+72,&length,4);
    uint64_t planesptr=0x1234; memcpy(inb+64,&planesptr,8);
    uint64_t userptr=0x5678; memcpy(inb+88+8,&userptr,8);
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,MEDIA_VIDIOC_QUERYBUF,inb,152,152)==8+152);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8+64)==planesptr);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8+88+8)==userptr);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8+88)==0xccccccccccccccccULL);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
