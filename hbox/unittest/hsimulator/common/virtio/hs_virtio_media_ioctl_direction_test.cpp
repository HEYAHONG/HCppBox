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
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,MEDIA_VIDIOC_QUERYCAP,NULL,0,104)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==25);
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,200,NULL,0,8)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==25);
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,999,MEDIA_VIDIOC_G_FMT,NULL,0,8)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==9);
    uint8_t in4[4]={1,2,3,4};
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,MEDIA_VIDIOC_STREAMON,in4,4,8)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(g.mock.last_code==MEDIA_VIDIOC_STREAMON && g.mock.last_dir==1);
    g.mock.ioctl_status=-HS_COMMON_VIRTIO_MEDIA_EIO;
    uint8_t in208[208]; memset(in208,0,sizeof(in208));
    HS_VIRTIO_TEST_CHECK(hs_media_test_ioctl(&g,sid,MEDIA_VIDIOC_G_FMT,in208,208,208)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==5);
    g.mock.ioctl_status=0;
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
