#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2,
            {HS_COMMON_VIRTIO_F_RING_RESET}));
    /* Public locked event API: updates visible state without taking the lock */
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g.dev.base);
    uint32_t lc = g.env.lock.lock_calls;
    uint32_t uc = g.env.lock.unlock_calls;
    hs_common_virtio_device_lock(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(g.env.lock.depth == 1);
    hs_common_virtio_gpu_event_display_set_locked(&g.dev);
    HS_VIRTIO_TEST_CHECK(g.env.lock.depth == 1);
    HS_VIRTIO_TEST_CHECK(g.env.lock.lock_calls == lc + 1);
    HS_VIRTIO_TEST_CHECK(g.env.lock.unlock_calls == uc);
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(g.env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK((g.dev.pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0);
    HS_VIRTIO_TEST_CHECK(g.dev.deferred_display_event == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen0 + 1);
    uint8_t cfg[4] = {0, 0, 0, 0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 0,
            cfg, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg[0] == 1);
    /* Repeating locked event set is idempotent */
    uint32_t gen1 = hs_common_virtio_device_config_generation_get(&g.dev.base);
    hs_common_virtio_device_lock(&g.dev.base);
    hs_common_virtio_gpu_event_display_set_locked(&g.dev);
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen1);
    /* Clear event then exercise the public self-locking wrapper */
    uint8_t one = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g.dev.base, 4,
            &one, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g.dev.base, 0,
            cfg, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg[0] == 0);
    uint32_t gen2 = hs_common_virtio_device_config_generation_get(&g.dev.base);
    lc = g.env.lock.lock_calls;
    uc = g.env.lock.unlock_calls;
    hs_common_virtio_gpu_event_display_set(&g.dev);
    HS_VIRTIO_TEST_CHECK(g.env.lock.lock_calls == lc + 1);
    HS_VIRTIO_TEST_CHECK(g.env.lock.unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(g.env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g.env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g.env.lock.max_depth == 1);
    HS_VIRTIO_TEST_CHECK(g.env.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK((g.dev.pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen2 + 1);
    /* Deferred cache when config updates are disallowed (suspended) */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g.dev.base, 4,
            &one, 1, false) == HS_COMMON_VIRTIO_OK);
    uint32_t gen3 = hs_common_virtio_device_config_generation_get(&g.dev.base);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspended = 1;
    hs_common_virtio_gpu_event_display_set_locked(&g.dev);
    HS_VIRTIO_TEST_CHECK(g.dev.deferred_display_event == 1);
    HS_VIRTIO_TEST_CHECK((g.dev.pending_events & VIRTIO_GPU_EVENT_DISPLAY) == 0);
    g.dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen3);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((g.dev.pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0);
    HS_VIRTIO_TEST_CHECK(g.dev.deferred_display_event == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g.dev.base) == gen3 + 1);
    /* NULL error handling for public event APIs */
    hs_common_virtio_gpu_event_display_set_locked(NULL);
    hs_common_virtio_gpu_event_display_set(NULL);
    /* Create an active pending GPU slot for public guest accessors */
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 24, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 32, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 36, 8);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    uint64_t tok = g.mock.last_token;
    void *ctx = g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(tok != 0);
    HS_VIRTIO_TEST_CHECK(ctx == (void *)&g.dev.slots[0]);
    HS_VIRTIO_TEST_CHECK(g.dev.slots[0].in_use == 1 && g.dev.slots[0].pending == 1);
    /* Valid accessors run under caller lock and do not acquire it themselves */
    uint8_t src[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t dst[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    uint8_t wbuf[8] = {0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98};
    memcpy(g.env.mem.buf + HS_GPU_TEST_DATA, src, sizeof(src));
    hs_common_virtio_device_lock(&g.dev.base);
    lc = g.env.lock.lock_calls;
    uc = g.env.lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(&g.dev, tok,
            ctx, HS_GPU_TEST_DATA, dst, sizeof(dst)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(memcmp(dst, src, sizeof(src)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(&g.dev, tok,
            ctx, HS_GPU_TEST_DATA, wbuf, sizeof(wbuf)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.env.lock.lock_calls == lc && g.env.lock.unlock_calls == uc);
    HS_VIRTIO_TEST_CHECK(g.env.lock.depth == 1);
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(memcmp(g.env.mem.buf + HS_GPU_TEST_DATA, wbuf, sizeof(wbuf)) == 0);
    /* Argument errors */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(NULL, tok, ctx,
            HS_GPU_TEST_DATA, dst, sizeof(dst)) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(NULL, tok, ctx,
            HS_GPU_TEST_DATA, wbuf, sizeof(wbuf)) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(&g.dev, 0, ctx,
            HS_GPU_TEST_DATA, dst, sizeof(dst)) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(&g.dev, 0, ctx,
            HS_GPU_TEST_DATA, wbuf, sizeof(wbuf)) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(&g.dev, tok, ctx,
            HS_GPU_TEST_DATA, NULL, sizeof(dst)) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(&g.dev, tok, ctx,
            HS_GPU_TEST_DATA, NULL, sizeof(wbuf)) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* Wrong token or wrong ctx must be rejected without touching guest memory */
    uint8_t sentinel[8] = {0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa};
    uint8_t poison[8] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
    uint8_t out[8];
    memset(out, 0x55, sizeof(out));
    memcpy(g.env.mem.buf + HS_GPU_TEST_DATA, sentinel, sizeof(sentinel));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(&g.dev, tok + 1,
            ctx, HS_GPU_TEST_DATA, out, sizeof(out)) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(out[0] == 0x55);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(&g.dev, tok,
            (void *)&g.dev.slots[1], HS_GPU_TEST_DATA, out, sizeof(out)) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(out[0] == 0x55);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(&g.dev, tok + 1,
            ctx, HS_GPU_TEST_DATA, poison, sizeof(poison)) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(&g.dev, tok,
            (void *)&g.dev.slots[1], HS_GPU_TEST_DATA, poison, sizeof(poison)) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(memcmp(g.env.mem.buf + HS_GPU_TEST_DATA, sentinel,
            sizeof(sentinel)) == 0);
    /* Stale token after async completion is rejected */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.slots[0].in_use == 0 && g.dev.slots[0].token == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(&g.dev, tok,
            ctx, HS_GPU_TEST_DATA, poison, sizeof(poison)) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(&g.dev, tok,
            ctx, HS_GPU_TEST_DATA, out, sizeof(out)) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(memcmp(g.env.mem.buf + HS_GPU_TEST_DATA, sentinel,
            sizeof(sentinel)) == 0);
    /* Stale token after queue reset is rejected */
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 24, 2);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 32, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ + 36, 8);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    uint64_t tok2 = g.mock.last_token;
    void *ctx2 = g.mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(tok2 != 0 && ctx2 == (void *)&g.dev.slots[0]);
    hs_vt_mmio_queue_reset(&g.dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g.dev.slots[0].in_use == 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cancel >= 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_write_locked(&g.dev, tok2,
            ctx2, HS_GPU_TEST_DATA, poison, sizeof(poison)) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_guest_read_locked(&g.dev, tok2,
            ctx2, HS_GPU_TEST_DATA, out, sizeof(out)) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(memcmp(g.env.mem.buf + HS_GPU_TEST_DATA, sentinel,
            sizeof(sentinel)) == 0);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
