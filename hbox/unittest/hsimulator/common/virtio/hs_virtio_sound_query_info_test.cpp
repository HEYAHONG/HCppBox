#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ, VIRTIO_SND_R_JACK_INFO);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+4,0);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,1);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,24);
    hs_sound_test_publish_ctrl(&g,16,4+24);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==28);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+4)==0x11);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+8)==1);
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_INFO);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,2);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,32);
    hs_sound_test_publish_ctrl(&g,16,4+64);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==68);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP+4)==0x21);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env,HS_SOUND_TEST_RESP+12)==(1ULL<<VIRTIO_SND_PCM_FMT_S16));
    /* out of range */
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ, VIRTIO_SND_R_JACK_INFO);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,2);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,24);
    hs_sound_test_publish_ctrl(&g,16,4+48);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_BAD_MSG);
    /* count 0 */
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_INFO);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,0);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,0);
    hs_sound_test_publish_ctrl(&g,16,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0],&g.env)==4);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
