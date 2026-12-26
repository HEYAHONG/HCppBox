#include "hs_virtio_sound_test_common.h"
static hs_sound_test_ctx_t g;
static hs_sound_test_ctx_t g2;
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
static void publish_tx(hs_sound_test_ctx_t *c, uint32_t sid, uint64_t req,
        uint64_t resp)
{
    memset(c->env.mem.buf + req, 0, 16);
    hs_m5_mem_wr32(&c->env, req, sid);
    hs_m5_publish_desc(&c->q[2], &c->env, req, 12, resp, 8);
}
static void publish_rx(hs_sound_test_ctx_t *c, uint32_t sid, uint64_t req,
        uint64_t resp)
{
    memset(c->env.mem.buf + req, 0, 8);
    hs_m5_mem_wr32(&c->env, req, sid);
    hs_m5_publish_desc(&c->q[3], &c->env, req, 4, resp, 16);
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g,
            {VIRTIO_SND_F_CTLS, HS_COMMON_VIRTIO_F_RING_RESET}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 1));
    publish_tx(&g, 0, HS_SOUND_TEST_REQ, HS_SOUND_TEST_RESP);
    publish_rx(&g, 1, HS_SOUND_TEST_REQ + 0x100, HS_SOUND_TEST_RESP + 0x100);
    hs_vt_notify(&g.dev.base, 2);
    hs_vt_notify(&g.dev.base, 3);
    int ti = active_slot_index(g.dev.tx_slots, 0);
    int ri = active_slot_index(g.dev.rx_slots, 1);
    HS_VIRTIO_TEST_CHECK(ti >= 0 && ri >= 0);
    uint64_t ttoken = g.dev.tx_slots[ti].token;
    uint64_t rtoken = g.dev.rx_slots[ri].token;
    HS_VIRTIO_TEST_CHECK(ttoken != 0 && rtoken != 0 && ttoken != rtoken);
    uint32_t cancels = g.mock.calls_cancel;
    /* tx queue reset must cancel tx token with slot ctx */
    hs_vt_mmio_queue_reset(&g.dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g.mock.last_token == ttoken);
    HS_VIRTIO_TEST_CHECK(g.mock.last_ctx == (void *)&g.dev.tx_slots[ti]);
    HS_VIRTIO_TEST_CHECK(g.dev.tx_slots[ti].active == 0 &&
            g.dev.tx_slots[ti].token == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.rx_slots[ri].active == 1);
    /* rx queue reset cancels rx token independently */
    hs_vt_mmio_queue_reset(&g.dev.mmio, 3);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel == cancels + 2);
    HS_VIRTIO_TEST_CHECK(g.mock.last_token == rtoken);
    HS_VIRTIO_TEST_CHECK(g.mock.last_ctx == (void *)&g.dev.rx_slots[ri]);
    HS_VIRTIO_TEST_CHECK(g.dev.rx_slots[ri].active == 0 &&
            g.dev.rx_slots[ri].token == 0);
    /* Recreate tx and rx slots; device reset must cancel both before backend reset */
    hs_m5_q_init(&g.q[2], &g.dev.base, &g.env, 2, 8);
    publish_tx(&g, 0, HS_SOUND_TEST_REQ, HS_SOUND_TEST_RESP);
    hs_vt_notify(&g.dev.base, 2);
    ti = active_slot_index(g.dev.tx_slots, 0);
    HS_VIRTIO_TEST_CHECK(ti >= 0);
    uint64_t ttoken2 = g.dev.tx_slots[ti].token;
    hs_m5_q_init(&g.q[3], &g.dev.base, &g.env, 3, 8);
    publish_rx(&g, 1, HS_SOUND_TEST_REQ + 0x100, HS_SOUND_TEST_RESP + 0x100);
    hs_vt_notify(&g.dev.base, 3);
    ri = active_slot_index(g.dev.rx_slots, 1);
    HS_VIRTIO_TEST_CHECK(ri >= 0);
    uint64_t rtoken2 = g.dev.rx_slots[ri].token;
    uint32_t resets = g.mock.calls_reset;
    hs_vt_mmio_queue_reset(&g.dev.mmio, 0); /* ensure control queue idle */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, 0) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel == cancels + 4);
    HS_VIRTIO_TEST_CHECK(g.mock.last_token == rtoken2);
    HS_VIRTIO_TEST_CHECK(g.mock.last_ctx == (void *)&g.dev.rx_slots[ri]);
    HS_VIRTIO_TEST_CHECK(g.dev.tx_slots[ti].active == 0 &&
            g.dev.tx_slots[ti].token == 0);
    HS_VIRTIO_TEST_CHECK(g.dev.rx_slots[ri].active == 0 &&
            g.dev.rx_slots[ri].token == 0);
    (void)ttoken2;
    HS_VIRTIO_TEST_CHECK(g.mock.calls_reset == resets + 1);
    hs_common_virtio_sound_deinit(&g.dev);
    /* deinit must cancel an in-flight tx slot as well */
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start(&g2, {VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g2, 0));
    publish_tx(&g2, 0, HS_SOUND_TEST_REQ, HS_SOUND_TEST_RESP);
    hs_vt_notify(&g2.dev.base, 2);
    int ti2 = active_slot_index(g2.dev.tx_slots, 0);
    HS_VIRTIO_TEST_CHECK(ti2 >= 0);
    uint64_t tok = g2.dev.tx_slots[ti2].token;
    uint32_t c2 = g2.mock.calls_cancel;
    hs_common_virtio_sound_deinit(&g2.dev);
    HS_VIRTIO_TEST_CHECK(g2.mock.calls_cancel == c2 + 1);
    HS_VIRTIO_TEST_CHECK(g2.mock.last_token == tok);
    HS_VIRTIO_TEST_CHECK(g2.mock.last_ctx == (void *)&g2.dev.tx_slots[ti2]);
    HS_VIRTIO_TEST_CHECK(g2.dev.tx_slots[ti2].active == 0 &&
            g2.dev.tx_slots[ti2].token == 0);
    return true;
}
int main(void){ return run()?0:1; }
