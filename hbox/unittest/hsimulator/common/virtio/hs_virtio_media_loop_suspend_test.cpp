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
    hs_m5_mem_wr32(&g.env,HS_MEDIA_TEST_REQ, VIRTIO_MEDIA_CMD_MUNMAP);
    hs_m5_mem_wr64(&g.env,HS_MEDIA_TEST_REQ+8,0);
    hs_m5_publish_desc(&g.q[0],&g.env,HS_MEDIA_TEST_REQ,8,HS_MEDIA_TEST_RESP,8);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==8);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended=1;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    uint32_t gen=hs_common_virtio_device_config_generation_get(&g.dev.base);
    hs_common_virtio_media_config_t nc=g.backend.config; nc.device_type=5;
    g.mock.next_config=nc; g.mock.next_config_enabled=1;
    hs_common_virtio_media_config_refresh(&g.dev);
    HS_VIRTIO_TEST_CHECK(g.dev.config.device_type==0 && g.dev.pending_config_valid==1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended=0;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,HS_COMMON_VIRTIO_STATUS_DRIVER_OK)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.config.device_type==5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen+1);
    hs_common_virtio_media_deinit(&g.dev);
    return true;
}
#ifdef HS_MEDIA_TEST_ERRNO_PUSH
#pragma pop_macro("errno")
#undef HS_MEDIA_TEST_ERRNO_PUSH
#endif
int main(void){ return run()?0:1; }
