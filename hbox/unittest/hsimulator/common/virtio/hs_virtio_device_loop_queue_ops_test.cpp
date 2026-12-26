#include "hs_virtio_test_common.h"

typedef struct
{
    uint32_t mode;
    hs_common_virtio_queue_t *q;
    hs_common_virtio_chain_t inflight;
    uint32_t pop_err;
    uint32_t peek_err;
    uint32_t complete_err;
    uint32_t calls;
} loop_ctx_t;

static hs_common_virtio_error_t test_loop(void *usr, const hs_common_virtio_device_t *dev)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    loop_ctx_t *ctx = (loop_ctx_t *)m->user_ctx;
    ctx->calls++;
    hs_common_virtio_chain_t chain;
    if(ctx->mode == 0)
    {
        hs_common_virtio_queue_cursor_t cur;
        hs_common_virtio_error_t err = hs_common_virtio_queue_peek_begin_locked(ctx->q, &cur);
        if(err != HS_COMMON_VIRTIO_OK) return err;
        err = hs_common_virtio_queue_peek_next_locked(ctx->q, &cur, &chain);
        if(err != HS_COMMON_VIRTIO_OK) return err;
        hs_common_virtio_queue_peek_rollback_locked(ctx->q, &cur);
        err = hs_common_virtio_queue_pop_locked(ctx->q, &chain);
        ctx->pop_err = (uint32_t)(err == HS_COMMON_VIRTIO_OK ? 0 : 1);
        if(err != HS_COMMON_VIRTIO_OK) return HS_COMMON_VIRTIO_OK;
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id; c.len = 0; c.ndescs = chain.ndescs; c.seq = chain.seq;
        err = hs_common_virtio_queue_complete_locked(ctx->q, &c, NULL);
        ctx->complete_err = (uint32_t)(err == HS_COMMON_VIRTIO_OK ? 0 : 1);
    }
    else
    {
        hs_common_virtio_chain_t tmp;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(ctx->q, &tmp);
        ctx->pop_err = (uint32_t)(err == HS_COMMON_VIRTIO_ERR_STATE ? 0 : 1);
        hs_common_virtio_queue_cursor_t cur;
        err = hs_common_virtio_queue_peek_begin_locked(ctx->q, &cur);
        ctx->peek_err = (uint32_t)(err == HS_COMMON_VIRTIO_ERR_STATE ? 0 : 1);
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = ctx->inflight.id; c.len = 0; c.ndescs = ctx->inflight.ndescs; c.seq = ctx->inflight.seq;
        err = hs_common_virtio_queue_complete_locked(ctx->q, &c, NULL);
        ctx->complete_err = (uint32_t)(err == HS_COMMON_VIRTIO_OK ? 0 : 1);
        if(err != HS_COMMON_VIRTIO_OK) return err;
    }
    (void)dev;
    return HS_COMMON_VIRTIO_OK;
}

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_t dev;
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.device_features = hs_virtio_test_features(HS_COMMON_VIRTIO_F_SUSPEND, 0xffffffffu, 0xffffffffu, 0xffffffffu);
    dev.ops.loop = test_loop;
    loop_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    dev.user_ctx = &ctx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    ctx.q = q;
    hs_virtio_test_split_desc(&mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_desc(&mem, 0x1000, 1, 0x4100, 4, 0, 0);
    hs_virtio_test_mem_store_u16(&mem, 0x2002, 1);
    hs_virtio_test_mem_store_u16(&mem, 0x2004, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.calls == 1 && ctx.pop_err == 0 && ctx.complete_err == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&mem, 0x3002) == 1);
    HS_VIRTIO_TEST_CHECK(q->inuse == 0);

    hs_virtio_test_mem_store_u16(&mem, 0x2002, 2);
    hs_virtio_test_mem_store_u16(&mem, 0x2006, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &ctx.inflight) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->inuse == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&dev.base));
    ctx.mode = 1;
    ctx.pop_err = 1; ctx.peek_err = 1; ctx.complete_err = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.calls == 2 && ctx.pop_err == 0 && ctx.peek_err == 0 && ctx.complete_err == 0);
    HS_VIRTIO_TEST_CHECK(q->inuse == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
