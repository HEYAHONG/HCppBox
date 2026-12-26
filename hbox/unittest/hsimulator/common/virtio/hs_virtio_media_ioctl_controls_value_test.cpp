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
    uint8_t inb[96]; memset(inb,0,sizeof(inb));
    uint32_t count=3; memcpy(inb+4,&count,4);
    uint64_t ctr=0x1000; memcpy(inb+24,&ctr,8);
    uint32_t sz0=0; memcpy(inb+32+4,&sz0,4);
    uint32_t sz1=4; memcpy(inb+52+4,&sz1,4);
    uint64_t ptr=0x1122334455667788ULL; memcpy(inb+52+12,&ptr,8);
    uint32_t sz2=4; memcpy(inb+72+4,&sz2,4); /* pointer union stays 0 */
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,MEDIA_VIDIOC_G_EXT_CTRLS,inb,96,96)==8+96);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8+24)==ctr);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP+8+44)==0xccccccccu);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8+64)==ptr);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8+84)==0);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
