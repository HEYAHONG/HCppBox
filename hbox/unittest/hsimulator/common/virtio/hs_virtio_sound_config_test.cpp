#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g, {VIRTIO_SND_F_CTLS}));
    uint8_t b[4]; uint32_t v=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g.dev.base)==16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,0,b,4,false)==HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v==1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,4,b,4,false)==HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v==2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,12,b,4,false)==HS_COMMON_VIRTIO_OK);
    memcpy(&v,b,4); HS_VIRTIO_TEST_CHECK(v==1);
    uint8_t one=0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base,0,&one,1,false)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(one==1);
    uint32_t gen=hs_common_virtio_device_config_generation_get(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base,0)==HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base)==gen+1);
    hs_common_virtio_sound_deinit(&g.dev);
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g, {VIRTIO_SND_F_CTLS}));
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
