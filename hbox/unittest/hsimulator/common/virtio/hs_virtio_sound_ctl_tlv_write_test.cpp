#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,{VIRTIO_SND_F_CTLS}));
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,VIRTIO_SND_R_CTL_TLV_WRITE);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+4,0);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,2);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,8);
    hs_sound_test_publish_ctrl(&g,24,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_tlv_write==1 && g.mock.last_tlv_len==8 && g.mock.last_tlv_type==2);
    memset(g.env.mem.buf+HS_SOUND_TEST_REQ,0,32);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ,VIRTIO_SND_R_CTL_TLV_COMMAND);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+4,0);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+8,3);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,4);
    hs_sound_test_publish_ctrl(&g,20,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_tlv_command==1);
    hs_m5_mem_wr32(&g.env,HS_SOUND_TEST_REQ+12,5);
    hs_sound_test_publish_ctrl(&g,21,4);
    hs_vt_notify(&g.dev.base,0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env,HS_SOUND_TEST_RESP)==VIRTIO_SND_S_BAD_MSG);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
