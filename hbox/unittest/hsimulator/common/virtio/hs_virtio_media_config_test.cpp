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
    uint8_t b[4]; uint32_t v=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g.dev.base)==40);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,0,b,4,false)==HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v==0x04000001u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,8,b,4,false)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0]=='v');
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,20,b,4,false)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0]==0);
    uint8_t x=9;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g.dev.base,0,&x,1,false)==HS_COMMON_VIRTIO_OK);
    uint32_t gen=hs_common_virtio_device_config_generation_get(&g.dev.base);
    g.mock.next_config= g.backend.config; g.mock.next_config.card[0]='X'; g.mock.next_config_enabled=1;
    hs_common_virtio_media_config_refresh(&g.dev);
    HS_VIRTIO_TEST_CHECK(g.dev.config.card[0]=='X');
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen+1);
    hs_common_virtio_media_config_refresh(&g.dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen+1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.config.card[0]=='X');
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
