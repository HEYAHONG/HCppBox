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
static int hol_write(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id,
        const uint8_t *data, uint32_t len, uint32_t *written,
        uint32_t *latency_bytes)
{
    if(stream_id == 0)
    {
        *written = 0;
        *latency_bytes = 0;
        return 0;
    }
    return hs_sound_mock_write(dev, token, ctx, stream_id, data, len, written,
            latency_bytes);
}
static int hol_read(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id,
        uint8_t *buf, uint32_t max_len, uint32_t *read_len,
        uint32_t *latency_bytes)
{
    if(stream_id == 0)
    {
        *read_len = 0;
        *latency_bytes = 0;
        return 0;
    }
    return hs_sound_mock_read(dev, token, ctx, stream_id, buf, max_len,
            read_len, latency_bytes);
}
static bool run(void)
{
    /* TX zero-progress stream0 must not block serviced stream1 */
    hs_sound_test_prepare(&g);
    g.backend.streams[1].direction = VIRTIO_SND_D_OUTPUT;
    g.backend.pcm_write = hol_write;
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start_prepared(&g, {VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 1));
    hs_sound_test_start_stream(&g, 0);
    hs_sound_test_start_stream(&g, 1);
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 16);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, 0);
    hs_m5_publish_desc(&g.q[2], &g.env, HS_SOUND_TEST_REQ, 12,
            HS_SOUND_TEST_RESP, 8);
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ + 0x100, 0, 16);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 0x100, 1);
    hs_m5_publish_desc(&g.q[2], &g.env, HS_SOUND_TEST_REQ + 0x100, 12,
            HS_SOUND_TEST_RESP + 0x100, 8);
    hs_vt_notify(&g.dev.base, 2);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[2], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g.env.mem, 2, 0) == 8);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP + 0x100) ==
            VIRTIO_SND_S_OK);
    int i0 = active_slot_index(g.dev.tx_slots, 0);
    HS_VIRTIO_TEST_CHECK(i0 >= 0);
    HS_VIRTIO_TEST_CHECK(g.dev.tx_slots[i0].consumed == 0);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.tx_slots, 1) < 0);
    hs_common_virtio_sound_deinit(&g.dev);
    /* RX zero-progress stream0 must not block serviced stream1 */
    hs_sound_test_prepare(&g);
    g.backend.streams[0].direction = VIRTIO_SND_D_INPUT;
    g.backend.pcm_read = hol_read;
    HS_VIRTIO_TEST_CHECK(hs_sound_test_start_prepared(&g, {VIRTIO_SND_F_CTLS}));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 0));
    HS_VIRTIO_TEST_CHECK(hs_sound_test_set_params_and_prepare(&g, 1));
    hs_sound_test_start_stream(&g, 0);
    hs_sound_test_start_stream(&g, 1);
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ, 0, 8);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ, 0);
    hs_m5_publish_desc(&g.q[3], &g.env, HS_SOUND_TEST_REQ, 4,
            HS_SOUND_TEST_RESP, 16);
    memset(g.env.mem.buf + HS_SOUND_TEST_REQ + 0x100, 0, 8);
    hs_m5_mem_wr32(&g.env, HS_SOUND_TEST_REQ + 0x100, 1);
    hs_m5_publish_desc(&g.q[3], &g.env, HS_SOUND_TEST_REQ + 0x100, 4,
            HS_SOUND_TEST_RESP + 0x100, 16);
    hs_vt_notify(&g.dev.base, 3);
    hs_vt_loop(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[3], &g.env) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g.env.mem, 3, 0) == 16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_SOUND_TEST_RESP + 0x108) ==
            VIRTIO_SND_S_OK);
    int r0 = active_slot_index(g.dev.rx_slots, 0);
    HS_VIRTIO_TEST_CHECK(r0 >= 0);
    HS_VIRTIO_TEST_CHECK(g.dev.rx_slots[r0].recorded == 0);
    HS_VIRTIO_TEST_CHECK(active_slot_index(g.dev.rx_slots, 1) < 0);
    hs_common_virtio_sound_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
