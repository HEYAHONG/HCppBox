#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static int immediate_release(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_release++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->last_stream = stream_id;
    return 0;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,
            {VIRTIO_SND_F_CTLS, HS_COMMON_VIRTIO_F_RING_RESET}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 2);
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 32);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 4, 0);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 8, 4096);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 12, 1024);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 16, 0);
    g.env.mem.buf[HS_SOUND_TEST_REQ + 20] = 2;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 21] = VIRTIO_SND_PCM_FMT_S16;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 22] = VIRTIO_SND_PCM_RATE_48000;
    g.mock.pending_next = 1;
    hs_sound_test_publish_ctrl(&g, 24, 4);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.active == 1 && g.dev.ctrl.pending == 1);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.phase == 1);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].releasing == 1);
    uint32_t cancels = g.mock.calls_cancel;
    hs_vt_mmio_queue_reset(&g.dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].releasing == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.active == 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g.mock.pending_valid == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 2);
    /* Reconfigure controlq after reset and retry SET_PARAMS; must complete OK */
    hs_m5_q_init(&g.q[0], &g.dev.base, &g.env, 0, 8);
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 32);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 4, 0);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 8, 4096);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 12, 1024);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 16, 0);
    g.env.mem.buf[HS_SOUND_TEST_REQ + 20] = 2;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 21] = VIRTIO_SND_PCM_FMT_S16;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 22] = VIRTIO_SND_PCM_RATE_48000;
    hs_sound_test_publish_ctrl(&g, 24, 4);
    hs_vt_notify(&g.dev.base, 0);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP) == VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 1);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].releasing == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.active == 0);
    hs_common_virtio_sound_deinit(&g.dev);
    /* Phase0: release succeeds synchronously, SET_PARAMS itself is PENDING */
    hs_sound_test_prepare(&g);
    g.backend.pcm_release = immediate_release;
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start_prepared(&g,
            {VIRTIO_SND_F_CTLS, HS_COMMON_VIRTIO_F_RING_RESET}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 32);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 4, 0);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 8, 4096);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 12, 1024);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 16, 0);
    g.env.mem.buf[HS_SOUND_TEST_REQ + 20] = 2;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 21] = VIRTIO_SND_PCM_FMT_S16;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 22] = VIRTIO_SND_PCM_RATE_48000;
    g.mock.pending_next = 1;
    hs_sound_test_publish_ctrl(&g, 24, 4);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.active == 1 && g.dev.ctrl.pending == 1);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.phase == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].releasing == 1);
    hs_vt_mmio_queue_reset(&g.dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].releasing == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.ctrl.active == 0);
    HS_VIRTIO_TEST_CHECK(g.mock.pending_valid == 0);
    hs_m5_q_init(&g.q[0], &g.dev.base, &g.env, 0, 8);
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 32);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 4, 0);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 8, 4096);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 12, 1024);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 16, 0);
    g.env.mem.buf[HS_SOUND_TEST_REQ + 20] = 2;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 21] = VIRTIO_SND_PCM_FMT_S16;
    g.env.mem.buf[HS_SOUND_TEST_REQ + 22] = VIRTIO_SND_PCM_RATE_48000;
    hs_sound_test_publish_ctrl(&g, 24, 4);
    hs_vt_notify(&g.dev.base, 0);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP) == VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 1);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].releasing == 0);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
