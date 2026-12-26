#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 1));
    hs_sound_test_start_stream(&g,1);
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,1);
    hs_m5_publish_desc(&g.q[3],&g.env,HS_SOUND_TEST_REQ,4,HS_SOUND_TEST_RESP,16);
    hs_vt_notify(&g.dev.base,3);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[3],&g.env)==16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+8)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+12)==42);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SOUND_TEST_RESP)==0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_read>=1 && g.mock.read_total==8);
    g.mock.fail_control=1;
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,1);
    hs_m5_publish_desc(&g.q[3],&g.env,HS_SOUND_TEST_REQ,4,HS_SOUND_TEST_RESP,16);
    hs_vt_notify(&g.dev.base,3);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[3],&g.env)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_IO_ERR);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
