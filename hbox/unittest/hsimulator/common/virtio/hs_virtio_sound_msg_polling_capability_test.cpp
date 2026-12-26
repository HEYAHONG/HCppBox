#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static bool run(void)
{
    hs_sound_test_prepare(&g);
    g.backend.flags = 0;
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start_prepared(&g, {VIRTIO_SND_F_CTLS}));
    /* PCM_INFO must not advertise MSG_POLLING when backend flag bit0 is clear */
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 32);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_INFO);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 4, 0);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 8, 1);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 12, 32);
    hs_sound_test_publish_ctrl(&g, 16, 4 + 32);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 36);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP) == VIRTIO_SND_S_OK);
    uint32_t advertised = hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP + 8);
    HS_VIRTIO_TEST_CHECK((advertised & (1u << VIRTIO_SND_PCM_F_MSG_POLLING)) == 0);
    HS_VIRTIO_TEST_CHECK((advertised & (1u << VIRTIO_SND_PCM_F_EVT_XRUNS)) != 0);
    /* Selecting bit2 without backend capability must fail with S_BAD_MSG */
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 64);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 4, 0);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 8, 4096);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 12, 1024);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 16,
            1u << VIRTIO_SND_PCM_F_MSG_POLLING);
    g.env.mem.buf[HS_SOUND_TEST_REQ + 20] = 2;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 21] = VIRTIO_SND_PCM_FMT_S16;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 22] = VIRTIO_SND_PCM_RATE_48000;
    hs_sound_test_publish_ctrl(&g, 24, 4);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP) == VIRTIO_SND_S_BAD_MSG);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 0);
    /* XRUN feature remains selectable without polling capability */
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 64);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 4, 0);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 8, 4096);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 12, 1024);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 16,
            1u << VIRTIO_SND_PCM_F_EVT_XRUNS);
    g.env.mem.buf[HS_SOUND_TEST_REQ + 20] = 2;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 21] = VIRTIO_SND_PCM_FMT_S16;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 22] = VIRTIO_SND_PCM_RATE_48000;
    hs_sound_test_publish_ctrl(&g, 24, 4);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP) == VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 1);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
