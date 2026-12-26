#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static int active_slot_index(hs_common_virtio_sound_io_slot_t *slots, uint32_t sid)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SND_MAX_PENDING_IO; i++)
    {
        if(slots[i].active && slots[i].stream_id == sid)
        {
            return (int)i;
        }
    }
    return -1;
}
static void publish_tx(uint32_t sid, uint64_t req, uint64_t resp)
{
    memset(g.env.mem.buf + req, 0, 16);
    hs_m5_mem_wr32(&g.env, req, sid);
    hs_m5_publish_desc(&g.q[2], &g.env, req, 12, resp, 8);
}
static void publish_rx(uint32_t sid, uint64_t req, uint64_t resp)
{
    memset(g.env.mem.buf + req, 0, 8);
    hs_m5_mem_wr32(&g.env, req, sid);
    hs_m5_publish_desc(&g.q[3], &g.env, req, 4, resp, 16);
}
static bool run(void)
{
    /* TX: PREPARED stream0 slot enqueued before STARTED stream1 slot must not block it */
    hs_sound_test_prepare(&g);
    g.backend.streams[1].direction = VIRTIO_SND_D_OUTPUT;
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start_prepared(&g, {VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 1));
    hs_sound_test_start_stream(&g, 1);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 2 && g.dev.streams[1].state == 3);
    publish_tx(0, HS_SOUND_TEST_REQ, HS_SOUND_TEST_RESP);
    publish_tx(1, HS_SOUND_TEST_REQ + 0x100, HS_SOUND_TEST_RESP + 0x100);
    hs_vt_notify(&g.dev.base, 2);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[2], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g.env.mem, 2, 0) == 8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP + 0x100) ==
            VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.tx_slots, 0) >= 0);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.tx_slots, 1) < 0);
    /* Starting stream0 lets its pre-buffered slot complete */
    hs_sound_test_start_stream(&g, 0);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[2], &g.env) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g.env.mem, 2, 1) == 8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP) == VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.tx_slots, 0) < 0);
    hs_common_virtio_sound_deinit(&g.dev);
    /* RX: PREPARED input stream0 slot enqueued before STARTED input stream1 slot */
    hs_sound_test_prepare(&g);
    g.backend.streams[0].direction = VIRTIO_SND_D_INPUT;
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start_prepared(&g, {VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 1));
    hs_sound_test_start_stream(&g, 1);
    HS_VIRTIO_TEST_CHECK(g.dev.streams[0].state == 2 && g.dev.streams[1].state == 3);
    publish_rx(0, HS_SOUND_TEST_REQ, HS_SOUND_TEST_RESP);
    publish_rx(1, HS_SOUND_TEST_REQ + 0x100, HS_SOUND_TEST_RESP + 0x100);
    hs_vt_notify(&g.dev.base, 3);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[3], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g.env.mem, 3, 0) == 16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP + 0x108) ==
            VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.rx_slots, 0) >= 0);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.rx_slots, 1) < 0);
    hs_sound_test_start_stream(&g, 0);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[3], &g.env) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g.env.mem, 3, 1) == 16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP + 8) ==
            VIRTIO_SND_S_OK);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.rx_slots, 0) < 0);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
