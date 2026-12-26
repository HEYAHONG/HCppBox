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
    uint8_t inb[88]; memset(inb,0,sizeof(inb));
    inb[4]=1; inb[60]=1;
    uint64_t *p=(uint64_t*)(inb+64); *p=0x1111ULL;
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,MEDIA_VIDIOC_QUERYBUF,inb,88,88)==8+88);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8+64)==0xccccccccccccccccULL);
    HS_VIRTIO_TEST_CHECK(g.mock.last_code==MEDIA_VIDIOC_QUERYBUF);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
