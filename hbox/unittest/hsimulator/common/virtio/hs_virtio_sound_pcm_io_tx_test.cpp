#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    hs_sound_test_start_stream(&g,0);
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,64);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,0);
    for(uint32_t i=0;i<8;i++) g.env.mem.buf[HS_SOUND_TEST_REQ+4+i]=(uint8_t)i;
    hs_m5_publish_desc(&g.q[2],&g.env,HS_SOUND_TEST_REQ,12,HS_SOUND_TEST_RESP,8);
    hs_vt_notify(&g.dev.base,2);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[2],&g.env)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+4)==42);
    HS_VIRTIO_TEST_CHECK(g.mock.written_total==8 && g.mock.calls_write>=1);
    g.mock.write_partial=4;
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,64);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,0);
    hs_m5_publish_desc(&g.q[2],&g.env,HS_SOUND_TEST_REQ,12,HS_SOUND_TEST_RESP,8);
    hs_vt_notify(&g.dev.base,2);
    HS_VIRTIO_TEST_CHECK(g.mock.written_total==16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
