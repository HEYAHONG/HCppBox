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
    HS_VIRTIO_TEST_CHECK(hs_media_test_mmap(&g,sid,0,0)==24);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+8)==0x1000);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_MEDIA_TEST_RESP+16)==0x1000);
    HS_VIRTIO_TEST_CHECK(hs_media_test_mmap(&g,sid,0,0)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==22);
    HS_VIRTIO_TEST_CHECK(hs_media_test_munmap(&g,0x1000)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(hs_media_test_munmap(&g,0x1000)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_MEDIA_TEST_RESP)==22);
    HS_VIRTIO_TEST_CHECK(hs_media_test_close(&g,sid)==0);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
