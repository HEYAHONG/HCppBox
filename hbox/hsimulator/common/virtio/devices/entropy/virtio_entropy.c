/***************************************************************
 * Name:      virtio_entropy.c
 * Purpose:   实现virtio-entropy设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_entropy.h"
#include <string.h>

#define VIRTIO_ENTROPY_STATE_IDLE 0u
#define VIRTIO_ENTROPY_STATE_NEED_DATA 1u
#define VIRTIO_ENTROPY_STATE_ASYNC_PENDING 2u
#define VIRTIO_ENTROPY_STATE_DONE 3u

static void hs_common_virtio_entropy_ctx_clear(hs_common_virtio_entropy_req_ctx_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->state = VIRTIO_ENTROPY_STATE_IDLE;
}

static int32_t hs_common_virtio_entropy_find_free_ctx(hs_common_virtio_entropy_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS; i++)
    {
        if(dev->ctx[i].state == VIRTIO_ENTROPY_STATE_IDLE &&
           dev->ctx[i].token == 0)
        {
            return (int32_t)i;
        }
    }
    return -1;
}

static bool hs_common_virtio_entropy_ctx_active(const hs_common_virtio_entropy_req_ctx_t *ctx)
{
    return ctx->state != VIRTIO_ENTROPY_STATE_IDLE || ctx->token != 0;
}

static hs_common_virtio_error_t hs_common_virtio_entropy_mark_done_locked(
        hs_common_virtio_entropy_t *dev, hs_common_virtio_entropy_req_ctx_t *ctx,
        uint32_t used_len, bool has_write)
{
    ctx->used_len = used_len;
    ctx->has_write = has_write ? 1u : 0u;
    ctx->done = 1;
    ctx->state = VIRTIO_ENTROPY_STATE_DONE;
    return hs_common_virtio_backend_mark_done_locked(&dev->helper,
            ctx->slot_index, ctx->token, used_len, has_write, true);
}

static hs_common_virtio_error_t hs_common_virtio_entropy_try_fill_locked(
        hs_common_virtio_entropy_t *dev, hs_common_virtio_entropy_req_ctx_t *ctx)
{
    if(ctx == NULL || ctx->state != VIRTIO_ENTROPY_STATE_NEED_DATA)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(ctx->written >= ctx->in_total)
    {
        return hs_common_virtio_entropy_mark_done_locked(dev, ctx, (uint32_t)ctx->written,
                ctx->written > 0);
    }
    uint64_t remain = ctx->in_total - ctx->written;
    size_t ask = remain < (uint64_t)HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE ?
                 (size_t)remain : (size_t)HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE;
    size_t produced = 0;
    hs_common_virtio_entropy_backend_result_t res =
        dev->backend_copy.fill(dev, ctx->token, ctx, ctx->chunk,
                ask, &produced);
    if(res == HS_COMMON_VIRTIO_ENTROPY_BACKEND_PENDING)
    {
        ctx->state = VIRTIO_ENTROPY_STATE_ASYNC_PENDING;
        ctx->async_pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    if(res == HS_COMMON_VIRTIO_ENTROPY_BACKEND_ERROR)
    {
        if(ctx->written > 0)
        {
            return hs_common_virtio_entropy_mark_done_locked(dev, ctx, (uint32_t)ctx->written, true);
        }
        return HS_COMMON_VIRTIO_OK;
    }
    if(res != HS_COMMON_VIRTIO_ENTROPY_BACKEND_OK)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(produced > ask)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(produced == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(&ctx->chain,
            &dev->base.mem, ctx->written, ctx->chunk, produced, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    ctx->written += produced;
    ctx->has_write = (ctx->written > 0) ? 1u : 0u;
    if(produced < ask || ctx->written >= ctx->in_total)
    {
        return hs_common_virtio_entropy_mark_done_locked(dev, ctx, (uint32_t)ctx->written, true);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_entropy_process_ctx_locked(
        hs_common_virtio_entropy_t *dev, hs_common_virtio_entropy_req_ctx_t *ctx)
{
    if(ctx == NULL || ctx->state == VIRTIO_ENTROPY_STATE_IDLE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(ctx->state == VIRTIO_ENTROPY_STATE_DONE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(ctx->async_ready)
    {
        uint64_t remain = ctx->in_total > ctx->written ?
                          ctx->in_total - ctx->written : 0;
        size_t ask = remain < (uint64_t)HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE ?
                     (size_t)remain : (size_t)HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE;
        if(ctx->async_len == 0 || ctx->async_len > ask)
        {
            ctx->async_ready = 0;
            ctx->state = VIRTIO_ENTROPY_STATE_NEED_DATA;
        }
        else
        {
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(&ctx->chain,
                    &dev->base.mem, ctx->written, ctx->chunk, ctx->async_len, NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            uint32_t got = ctx->async_len;
            ctx->written += got;
            ctx->has_write = 1;
            ctx->async_ready = 0;
            ctx->async_len = 0;
            if(ctx->written >= ctx->in_total || (size_t)got < ask)
            {
                return hs_common_virtio_entropy_mark_done_locked(dev, ctx,
                        (uint32_t)ctx->written, true);
            }
            ctx->state = VIRTIO_ENTROPY_STATE_NEED_DATA;
        }
    }
    if(ctx->state == VIRTIO_ENTROPY_STATE_NEED_DATA)
    {
        return hs_common_virtio_entropy_try_fill_locked(dev, ctx);
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_entropy_cleanup_done_locked(hs_common_virtio_entropy_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS; i++)
    {
        hs_common_virtio_entropy_req_ctx_t *ctx = &dev->ctx[i];
        if(ctx->state != VIRTIO_ENTROPY_STATE_DONE)
        {
            continue;
        }
        bool slot_released = true;
        if(ctx->slot_index >= HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS)
        {
            slot_released = true;
        }
        else if(dev->helper.slots != NULL &&
                ctx->slot_index < dev->helper.slot_count)
        {
            hs_common_virtio_backend_slot_t *slot = &dev->helper.slots[ctx->slot_index];
            if(slot->in_use && slot->token == ctx->token)
            {
                slot_released = false;
            }
        }
        if(slot_released)
        {
            hs_common_virtio_entropy_ctx_clear(ctx);
        }
    }
}

static bool hs_common_virtio_entropy_has_active_ctx(const hs_common_virtio_entropy_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS; i++)
    {
        if(hs_common_virtio_entropy_ctx_active(&dev->ctx[i]))
        {
            return true;
        }
    }
    return false;
}

static void hs_common_virtio_entropy_cancel_all_locked(hs_common_virtio_entropy_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS; i++)
    {
        hs_common_virtio_entropy_req_ctx_t *ctx = &dev->ctx[i];
        if(hs_common_virtio_entropy_ctx_active(ctx) && ctx->token != 0 &&
           dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev, ctx->token, ctx);
        }
        hs_common_virtio_entropy_ctx_clear(ctx);
    }
}

static hs_common_virtio_error_t hs_common_virtio_entropy_get_features(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    if(out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_entropy_validate_features(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_entropy_queue_size_max_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? HS_COMMON_VIRTIO_ENTROPY_REQUESTQ_SIZE_MAX : 0u;
}

static uint32_t hs_common_virtio_entropy_queue_role_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? 1u : 0u;
}

static hs_common_virtio_error_t hs_common_virtio_entropy_queue_notify(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev;
    (void)notify;
    hs_common_virtio_entropy_t *d = (hs_common_virtio_entropy_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&d->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_entropy_cleanup_done_locked(d);
    while(true)
    {
        int32_t ci = hs_common_virtio_entropy_find_free_ctx(d);
        if(ci < 0)
        {
            break;
        }
        hs_common_virtio_queue_cursor_t cursor;
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err =
            hs_common_virtio_queue_peek_begin_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_queue_peek_next_locked(q, &cursor, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            return err;
        }
        uint64_t in_total = chain.writable_len;
        if(in_total > 0xffffffffULL)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_virtio_entropy_req_ctx_t *ctx = &d->ctx[ci];
        memset(ctx, 0, sizeof(*ctx));
        ctx->chain = chain;
        ctx->in_total = in_total;
        ctx->generation = d->priv_generation;
        uint32_t slot_index = 0;
        uint64_t token = 0;
        err = hs_common_virtio_backend_enqueue_locked(&d->helper, q, &chain, ctx,
                &slot_index, &token);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            hs_common_virtio_entropy_ctx_clear(ctx);
            break;
        }
        ctx->slot_index = slot_index;
        ctx->token = token;
        ctx->state = VIRTIO_ENTROPY_STATE_NEED_DATA;
        if(in_total == 0)
        {
            ctx->zero_len = 1;
            err = hs_common_virtio_entropy_mark_done_locked(d, ctx, 0, false);
        }
        else
        {
            err = hs_common_virtio_entropy_try_fill_locked(d, ctx);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    d->queue_notify_pending = 0;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_entropy_queue_reset(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    (void)dev;
    hs_common_virtio_entropy_t *d = (hs_common_virtio_entropy_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    d->priv_generation++;
    hs_common_virtio_entropy_cancel_all_locked(d);
    (void)hs_common_virtio_backend_cancel_queue_locked(&d->helper, 0);
    d->queue_notify_pending = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_entropy_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_entropy_t *d = (hs_common_virtio_entropy_t *)dev;
    if(d == NULL)
    {
        return;
    }
    d->priv_generation++;
    hs_common_virtio_entropy_cancel_all_locked(d);
    (void)hs_common_virtio_backend_cancel_all_locked(&d->helper);
    d->queue_notify_pending = 0;
}

static hs_common_virtio_error_t hs_common_virtio_entropy_loop_internal(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_entropy_t *d = (hs_common_virtio_entropy_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_error_t err = HS_COMMON_VIRTIO_OK;
    int32_t idx = d->helper.head[0];
    while(idx >= 0 && (uint32_t)idx < d->helper.slot_count)
    {
        hs_common_virtio_backend_slot_t *slot = &d->helper.slots[idx];
        int32_t next = slot->next;
        if(slot->in_use && slot->ctx != NULL)
        {
            hs_common_virtio_entropy_req_ctx_t *ctx =
                (hs_common_virtio_entropy_req_ctx_t *)slot->ctx;
            err = hs_common_virtio_entropy_process_ctx_locked(d, ctx);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        idx = next;
    }
    err = hs_common_virtio_backend_loop_locked(&d->helper);
    hs_common_virtio_entropy_cleanup_done_locked(d);
    return err;
}

static hs_common_virtio_suspend_result_t hs_common_virtio_entropy_suspend_ready(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_entropy_t *d = (hs_common_virtio_entropy_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(hs_common_virtio_entropy_has_active_ctx(d))
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(d->backend_copy.suspend != NULL)
    {
        return d->backend_copy.suspend(d, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t hs_common_virtio_entropy_ops_init(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_entropy_t *d = (hs_common_virtio_entropy_t *)dev;
    if(d == NULL || d->backend == NULL || d->backend->fill == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&d->backend_copy, 0, sizeof(d->backend_copy));
    d->backend_copy = *d->backend;
    d->backend = &d->backend_copy;
    d->priv_generation = 0;
    d->queue_notify_pending = 0;
    d->reserved_flags = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS; i++)
    {
        hs_common_virtio_entropy_ctx_clear(&d->ctx[i]);
    }
    return hs_common_virtio_backend_init(&d->helper, &d->base, d->slots,
            HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS);
}

static void hs_common_virtio_entropy_ops_deinit(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_entropy_t *d = (hs_common_virtio_entropy_t *)dev;
    if(d == NULL)
    {
        return;
    }
    hs_common_virtio_entropy_cancel_all_locked(d);
    (void)hs_common_virtio_backend_cancel_all_locked(&d->helper);
    hs_common_virtio_backend_deinit(&d->helper);
    if(d->backend != NULL && d->backend->deinit != NULL)
    {
        d->backend->deinit(d);
    }
}

void hs_common_virtio_entropy_complete_locked(hs_common_virtio_entropy_t *dev,
        void *ctxp, uint64_t token, const uint8_t *data, size_t len)
{
    if(dev == NULL || ctxp == NULL || data == NULL || token == 0 ||
       len == 0 || len > HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE)
    {
        return;
    }
    hs_common_virtio_entropy_req_ctx_t *ctx = NULL;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS; i++)
    {
        if((void *)&dev->ctx[i] == ctxp)
        {
            ctx = &dev->ctx[i];
            break;
        }
    }
    if(ctx == NULL || ctx->token != token ||
       ctx->generation != dev->priv_generation ||
       !ctx->async_pending || ctx->state != VIRTIO_ENTROPY_STATE_ASYNC_PENDING)
    {
        return;
    }
    memcpy(ctx->chunk, data, len);
    ctx->async_len = (uint32_t)len;
    ctx->async_pending = 0;
    ctx->async_ready = 1;
}

void hs_common_virtio_entropy_complete(hs_common_virtio_entropy_t *dev,
        void *ctx, uint64_t token, const uint8_t *data, size_t len)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_entropy_complete_locked(dev, ctx, token, data, len);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

size_t hs_common_virtio_entropy_get_size(void)
{
    return sizeof(hs_common_virtio_entropy_t);
}

hs_common_virtio_error_t hs_common_virtio_entropy_init(
        hs_common_virtio_entropy_t *dev,
        const hs_common_virtio_entropy_backend_t *backend,
        const hs_common_virtio_entropy_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_ENTROPY;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 0;
    ops->queue_count_max = 1;
    ops->get_features = hs_common_virtio_entropy_get_features;
    ops->validate_features = hs_common_virtio_entropy_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = NULL;
    ops->config_read = NULL;
    ops->config_write = NULL;
    ops->queue_size_max_get = hs_common_virtio_entropy_queue_size_max_get;
    ops->queue_role_get = hs_common_virtio_entropy_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = hs_common_virtio_entropy_queue_notify;
    ops->queue_reset = hs_common_virtio_entropy_queue_reset;
    ops->suspend_ready = hs_common_virtio_entropy_suspend_ready;
    ops->reset = hs_common_virtio_entropy_reset;
    ops->loop = hs_common_virtio_entropy_loop_internal;
    ops->init = hs_common_virtio_entropy_ops_init;
    ops->deinit = hs_common_virtio_entropy_ops_deinit;
    hs_common_virtio_device_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ops = ops;
    cfg.usr = dev;
    cfg.mem = runtime->mem;
    cfg.lock = runtime->lock;
    cfg.irq = runtime->irq;
    cfg.irq_usr = runtime->irq_usr;
    cfg.transport_version = runtime->transport_version;
    hs_common_virtio_error_t err = hs_common_virtio_device_init(&dev->base, &cfg);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_mmio_init(&dev->mmio, &dev->base, runtime->transport_version);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        hs_common_virtio_device_deinit(&dev->base);
        return err;
    }
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_entropy_deinit(hs_common_virtio_entropy_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_entropy_loop(hs_common_virtio_entropy_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void hs_common_virtio_entropy_runtime_init(hs_common_virtio_entropy_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_entropy_runtime_set_io(hs_common_virtio_entropy_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr)
{
    if(runtime == NULL)
    {
        return;
    }
    if(mem != NULL)
    {
        runtime->mem = *mem;
    }
    else
    {
        hs_common_virtio_guest_mem_init(&runtime->mem);
    }
    if(lock != NULL)
    {
        runtime->lock = *lock;
    }
    else
    {
        hs_common_virtio_lock_init(&runtime->lock);
    }
    runtime->irq = irq;
    runtime->irq_usr = irq_usr;
}

void hs_common_virtio_entropy_runtime_get_io(const hs_common_virtio_entropy_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr)
{
    if(mem != NULL)
    {
        if(runtime != NULL)
        {
            *mem = runtime->mem;
        }
        else
        {
            hs_common_virtio_guest_mem_init(mem);
        }
    }
    if(lock != NULL)
    {
        if(runtime != NULL)
        {
            *lock = runtime->lock;
        }
        else
        {
            hs_common_virtio_lock_init(lock);
        }
    }
    if(irq != NULL)
    {
        *irq = runtime != NULL ? runtime->irq : NULL;
    }
    if(irq_usr != NULL)
    {
        *irq_usr = runtime != NULL ? runtime->irq_usr : NULL;
    }
}

void hs_common_virtio_entropy_runtime_set_transport_version(hs_common_virtio_entropy_runtime_t *runtime,
        uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_entropy_runtime_get_transport_version(const hs_common_virtio_entropy_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_entropy_backend_init(hs_common_virtio_entropy_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_entropy_backend_set_usr(hs_common_virtio_entropy_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_entropy_backend_get_usr(
        const hs_common_virtio_entropy_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_entropy_backend_set_callbacks(
        hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_entropy_backend_result_t (*fill)(hs_common_virtio_entropy_t *dev,
                uint64_t token, void *ctx, uint8_t *buf, size_t max_len,
                size_t *produced),
        void (*cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx))
{
    if(backend == NULL)
    {
        return;
    }
    backend->fill = fill;
    backend->cancel = cancel;
}

void hs_common_virtio_entropy_backend_get_callbacks(
        const hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_entropy_backend_result_t (**fill)(hs_common_virtio_entropy_t *dev,
                uint64_t token, void *ctx, uint8_t *buf, size_t max_len,
                size_t *produced),
        void (**cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx))
{
    if(fill != NULL)
    {
        *fill = backend != NULL ? backend->fill : NULL;
    }
    if(cancel != NULL)
    {
        *cancel = backend != NULL ? backend->cancel : NULL;
    }
}

void hs_common_virtio_entropy_backend_set_lifecycle(
        hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_entropy_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_entropy_t *dev))
{
    if(backend == NULL)
    {
        return;
    }
    backend->suspend = suspend;
    backend->deinit = deinit;
}

void hs_common_virtio_entropy_backend_get_lifecycle(
        const hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_entropy_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_entropy_t *dev))
{
    if(suspend != NULL)
    {
        *suspend = backend != NULL ? backend->suspend : NULL;
    }
    if(deinit != NULL)
    {
        *deinit = backend != NULL ? backend->deinit : NULL;
    }
}

