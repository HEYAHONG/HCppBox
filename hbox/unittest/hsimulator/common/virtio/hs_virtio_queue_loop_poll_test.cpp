#include "hs_virtio_test_common.h"

typedef struct
{
    uint32_t mode;
    uint32_t calls;
    hs_common_virtio_queue_t *q;
    hs_common_virtio_chain_t inflight;
    uint32_t pop_err;
    uint32_t peek_err;
    uint32_t complete_err;
    uint32_t notify_allowed;
    uint32_t has_avail;
} poll_ctx_t;

static hs_common_virtio_error_t test_loop(void *usr, const hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    poll_ctx_t *ctx = (poll_ctx_t *)m->user_ctx;
    ctx->calls++;
    bool has = false;
    hs_common_virtio_error_t err = hs_common_virtio_queue_has_avail_locked(ctx->q, &has);
    ctx->has_avail = (err == HS_COMMON_VIRTIO_OK && has) ? 1u : 0u;
    if(ctx->mode == 0)
    {
        hs_common_virtio_chain_t chain;
        err = hs_common_virtio_queue_pop_locked(ctx->q, &chain);
        ctx->pop_err = (err == HS_COMMON_VIRTIO_OK) ? 0u : 1u;
        if(err != HS_COMMON_VIRTIO_OK) return err;
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id; c.len = 0; c.ndescs = chain.ndescs; c.seq = chain.seq;
        err = hs_common_virtio_queue_complete_locked(ctx->q, &c, NULL);
        ctx->complete_err = (err == HS_COMMON_VIRTIO_OK) ? 0u : 1u;
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_chain_t tmp;
    err = hs_common_virtio_queue_pop_locked(ctx->q, &tmp);
    ctx->pop_err = (err == HS_COMMON_VIRTIO_ERR_STATE) ? 0u : 1u;
    hs_common_virtio_queue_cursor_t cur;
    err = hs_common_virtio_queue_peek_begin_locked(ctx->q, &cur);
    ctx->peek_err = (err == HS_COMMON_VIRTIO_ERR_STATE) ? 0u : 1u;
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = ctx->inflight.id; c.len = 0; c.ndescs = ctx->inflight.ndescs; c.seq = ctx->inflight.seq;
    err = hs_common_virtio_queue_complete_batch_locked(ctx->q, &c, 1, true, NULL);
    ctx->complete_err = (err == HS_COMMON_VIRTIO_OK) ? 0u : 1u;
    ctx->notify_allowed = hs_common_virtio_queue_notify_used_locked(ctx->q) ? 1u : 0u;
    return err;
}

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_SUSPEND);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, false, 4));
    fx.dev.ops.loop = test_loop;
    poll_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.q = fx.q;
    fx.dev.user_ctx = &ctx;
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 1, 0);
    hs_virtio_test_split_avail(&fx.mem, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.calls == 1 && ctx.has_avail == 1 && ctx.pop_err == 0 && ctx.complete_err == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->inuse == 0 && fx.q->used_idx == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &ctx.inflight) == HS_COMMON_VIRTIO_ERR_EMPTY);

    hs_virtio_test_split_ring(&fx.mem, 1, 0);
    hs_virtio_test_split_avail(&fx.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &ctx.inflight) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&fx.dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&fx.dev.base));
    ctx.mode = 1;
    ctx.pop_err = 1; ctx.peek_err = 1; ctx.complete_err = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.calls == 2 && ctx.pop_err == 0 && ctx.peek_err == 0 && ctx.complete_err == 0);
    HS_VIRTIO_TEST_CHECK(ctx.notify_allowed == 1);
    HS_VIRTIO_TEST_CHECK(fx.q->inuse == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&fx.dev.base));
    uint32_t calls = ctx.calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&fx.dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&fx.dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.calls == calls);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&fx.dev.base));
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
