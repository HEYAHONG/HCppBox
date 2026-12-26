#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,16);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,VIRTIO_SND_R_CTL_TLV_READ);
    hs_sound_test_publish_ctrl(&g,8,4+8+8);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+4)==1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+8)==8);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==20);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env,HS_SOUND_TEST_RESP+12)==1);
    hs_sound_test_publish_ctrl(&g,8,8);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==4);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
