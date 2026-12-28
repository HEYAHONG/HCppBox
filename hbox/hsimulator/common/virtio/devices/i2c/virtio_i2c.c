/***************************************************************
 * Name:      virtio_i2c.c
 * Purpose:   实现virtio-i2c设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_i2c.h"
#include <string.h>

#define VIRTIO_I2C_STATE_IDLE 0u
#define VIRTIO_I2C_STATE_SYNC_ACTIVE 1u
#define VIRTIO_I2C_STATE_WAIT 2u
#define VIRTIO_I2C_STATE_DONE 3u

static void hs_common_virtio_i2c_ctx_clear(hs_common_virtio_i2c_t *dev)
{
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.state = VIRTIO_I2C_STATE_IDLE;
    dev->active_buf.ctx = NULL;
    dev->active_buf.len = 0;
}

static uint64_t hs_common_virtio_i2c_next_token(hs_common_virtio_i2c_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

static bool hs_common_virtio_i2c_ctx_aligned(const hs_common_virtio_i2c_req_ctx_t *ctx)
{
    return ctx != NULL &&
           (((uintptr_t)ctx) % _Alignof(hs_common_virtio_i2c_req_ctx_t)) == 0;
}

static bool hs_common_virtio_i2c_accessor_read(hs_common_virtio_i2c_req_ctx_t *ctx,
        uint64_t token, uint32_t generation, size_t off, uint8_t *data, size_t len)
{
    if(!hs_common_virtio_i2c_ctx_aligned(ctx))
    {
        return false;
    }
    if(ctx->owner == NULL ||
       (((uintptr_t)ctx->owner) % _Alignof(hs_common_virtio_i2c_t)) != 0)
    {
        return false;
    }
    hs_common_virtio_i2c_t *dev = ctx->owner;
    if(ctx != &dev->active_ctx || token == 0 || token != ctx->token ||
       generation != ctx->generation ||
       (ctx->state != VIRTIO_I2C_STATE_SYNC_ACTIVE &&
        ctx->state != VIRTIO_I2C_STATE_WAIT) ||
       ctx->done || ctx->is_read ||
       dev->active_buf.len != ctx->buf_len)
    {
        return false;
    }
    uint64_t end = (uint64_t)off + (uint64_t)len;
    if(end > (uint64_t)ctx->buf_len || (len > 0 && data == NULL))
    {
        return false;
    }
    return hs_common_virtio_chain_read(&ctx->chain, &dev->base.mem,
            (uint64_t)ctx->buf_out_offset + (uint64_t)off, data, len, NULL) ==
            HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_i2c_accessor_write(hs_common_virtio_i2c_req_ctx_t *ctx,
        uint64_t token, uint32_t generation, size_t off, const uint8_t *data, size_t len)
{
    if(!hs_common_virtio_i2c_ctx_aligned(ctx))
    {
        return false;
    }
    if(ctx->owner == NULL ||
       (((uintptr_t)ctx->owner) % _Alignof(hs_common_virtio_i2c_t)) != 0)
    {
        return false;
    }
    hs_common_virtio_i2c_t *dev = ctx->owner;
    if(ctx != &dev->active_ctx || token == 0 || token != ctx->token ||
       generation != ctx->generation ||
       (ctx->state != VIRTIO_I2C_STATE_SYNC_ACTIVE &&
        ctx->state != VIRTIO_I2C_STATE_WAIT) ||
       ctx->done || !ctx->is_read ||
       dev->active_buf.len != ctx->buf_len)
    {
        return false;
    }
    uint64_t end = (uint64_t)off + (uint64_t)len;
    if(end > (uint64_t)ctx->buf_len || (len > 0 && data == NULL))
    {
        return false;
    }
    if((uint64_t)off != (uint64_t)ctx->rx_written)
    {
        return false;
    }
    if(len == 0)
    {
        return true;
    }
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(&ctx->chain,
            &dev->base.mem, (uint64_t)ctx->buf_out_offset + (uint64_t)off,
            data, len, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    ctx->rx_written += (uint32_t)len;
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_complete_chain_locked(
        hs_common_virtio_i2c_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.len = used_len;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.has_write = has_write ? 1u : 0u;
    return hs_common_virtio_queue_complete_locked(q, &c, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_i2c_write_status_locked(
        hs_common_virtio_i2c_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t status_off, uint8_t status)
{
    uint8_t b = status;
    return hs_common_virtio_chain_write(chain, &dev->base.mem, status_off, &b, 1, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_i2c_finish_status_locked(
        hs_common_virtio_i2c_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t status_off, uint32_t used_len, uint8_t status,
        bool update_group, bool fail_next)
{
    hs_common_virtio_error_t err = hs_common_virtio_i2c_write_status_locked(dev, chain,
            status_off, status);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_i2c_complete_chain_locked(dev, chain, used_len, true);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(update_group && status != HS_COMMON_VIRTIO_I2C_MSG_OK)
    {
        dev->group_failed = fail_next ? 1u : 0u;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_finalize_active_locked(
        hs_common_virtio_i2c_t *dev)
{
    hs_common_virtio_i2c_req_ctx_t *ctx = &dev->active_ctx;
    if(ctx->state != VIRTIO_I2C_STATE_WAIT && ctx->state != VIRTIO_I2C_STATE_SYNC_ACTIVE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_chain_t chain = ctx->chain;
    uint32_t status_off = ctx->status_off;
    uint32_t used_len = ctx->used_len;
    uint8_t status = ctx->status;
    bool fail_next = ctx->fail_next != 0;
    bool is_read = ctx->is_read != 0;
    uint32_t buf_len = ctx->buf_len;
    uint32_t rx_written = ctx->rx_written;
    if(status == HS_COMMON_VIRTIO_I2C_MSG_OK && is_read && rx_written != buf_len)
    {
        status = HS_COMMON_VIRTIO_I2C_MSG_ERR;
    }
    hs_common_virtio_error_t err = hs_common_virtio_i2c_finish_status_locked(dev, &chain,
            status_off, used_len, status, true, fail_next);
    hs_common_virtio_i2c_ctx_clear(dev);
    return err;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_handle_chain_locked(
        hs_common_virtio_i2c_t *dev, const hs_common_virtio_chain_t *chain)
{
    uint64_t out_len = chain->readable_len;
    uint64_t in_len = chain->writable_len;
    if(in_len == 0)
    {
        return hs_common_virtio_i2c_complete_chain_locked(dev, chain, 0, false);
    }
    if(out_len < 8)
    {
        return hs_common_virtio_i2c_finish_status_locked(dev, chain, (uint32_t)(in_len - 1),
                (uint32_t)in_len, HS_COMMON_VIRTIO_I2C_MSG_ERR, false, false);
    }
    uint8_t hdr[8];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
            &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint16_t addr = hs_common_virtio_decode_u16(hdr, false);
    uint32_t flags = hs_common_virtio_decode_u32(hdr + 4, false);
    bool is_read = (flags & HS_COMMON_VIRTIO_I2C_FLAGS_M_RD) != 0;
    bool fail_next = (flags & HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT) != 0;
    uint32_t status_off = is_read ? (uint32_t)(in_len - 1) : 0u;
    uint32_t used_len = is_read ? (uint32_t)in_len : 1u;
    if((addr & 1u) != 0 || (flags & ~3u) != 0)
    {
        return hs_common_virtio_i2c_finish_status_locked(dev, chain, status_off, used_len,
                HS_COMMON_VIRTIO_I2C_MSG_ERR, true, fail_next);
    }
    if(dev->group_failed)
    {
        return hs_common_virtio_i2c_finish_status_locked(dev, chain, status_off, used_len,
                HS_COMMON_VIRTIO_I2C_MSG_ERR, true, fail_next);
    }
    uint64_t buf_len64 = is_read ? (in_len - 1) : (out_len - 8);
    if(buf_len64 > 0xffffffffULL || in_len > 0xffffffffULL)
    {
        return hs_common_virtio_i2c_finish_status_locked(dev, chain, status_off, used_len,
                HS_COMMON_VIRTIO_I2C_MSG_ERR, true, fail_next);
    }
    uint32_t buf_len = (uint32_t)buf_len64;
    uint32_t in_len32 = (uint32_t)in_len;
    uint64_t token = hs_common_virtio_i2c_next_token(dev);
    hs_common_virtio_i2c_ctx_clear(dev);
    hs_common_virtio_i2c_req_ctx_t *ctx = &dev->active_ctx;
    ctx->chain = *chain;
    ctx->token = token;
    ctx->generation = dev->priv_generation;
    ctx->addr = addr;
    ctx->flags = (uint16_t)flags;
    ctx->buf_len = buf_len;
    ctx->in_len = in_len32;
    ctx->buf_out_offset = is_read ? 0u : 8u;
    ctx->status_off = status_off;
    ctx->state = VIRTIO_I2C_STATE_SYNC_ACTIVE;
    ctx->status = HS_COMMON_VIRTIO_I2C_MSG_ERR;
    ctx->is_read = is_read ? 1u : 0u;
    ctx->fail_next = fail_next ? 1u : 0u;
    ctx->has_write = 1;
    ctx->used_is_in_len = is_read ? 1u : 0u;
    ctx->done = 0;
    ctx->async_pending = 0;
    ctx->used_len = used_len;
    ctx->rx_written = 0;
    ctx->owner = dev;
    dev->active_buf.ctx = ctx;
    dev->active_buf.len = buf_len;
    dev->active_buf.read = hs_common_virtio_i2c_accessor_read;
    dev->active_buf.write = hs_common_virtio_i2c_accessor_write;
    hs_common_virtio_i2c_backend_result_t res = dev->backend_copy.xfer(
            dev, token, ctx, addr, flags, is_read, &dev->active_buf);
    if(res == HS_COMMON_VIRTIO_I2C_BACKEND_PENDING)
    {
        ctx->state = VIRTIO_I2C_STATE_WAIT;
        ctx->async_pending = 1;
        ctx->done = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    ctx->status = (res == HS_COMMON_VIRTIO_I2C_BACKEND_OK) ?
            HS_COMMON_VIRTIO_I2C_MSG_OK : HS_COMMON_VIRTIO_I2C_MSG_ERR;
    ctx->done = 1;
    ctx->async_pending = 0;
    return hs_common_virtio_i2c_finalize_active_locked(dev);
}

static hs_common_virtio_error_t hs_common_virtio_i2c_process_locked(hs_common_virtio_i2c_t *dev,
        bool active)
{
    hs_common_virtio_i2c_req_ctx_t *ctx = &dev->active_ctx;
    if(ctx->state == VIRTIO_I2C_STATE_WAIT && ctx->done)
    {
        hs_common_virtio_error_t err = hs_common_virtio_i2c_finalize_active_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(ctx->state == VIRTIO_I2C_STATE_WAIT)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    while(dev->active_ctx.state == VIRTIO_I2C_STATE_IDLE)
    {
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_i2c_handle_chain_locked(dev, &chain);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(dev->active_ctx.state != VIRTIO_I2C_STATE_IDLE)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_get_features(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    if(out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_validate_features(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    if(guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_feature_test(guest,
            HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_i2c_queue_size_max_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? HS_COMMON_VIRTIO_I2C_REQUESTQ_SIZE_MAX : 0u;
}

static uint32_t hs_common_virtio_i2c_queue_role_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? 1u : 0u;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_queue_notify(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev;
    (void)notify;
    hs_common_virtio_i2c_t *d = (hs_common_virtio_i2c_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(!hs_common_virtio_device_feature_negotiated_locked(&d->base,
            HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    d->request_work_pending = 1;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_queue_reset(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    (void)dev;
    hs_common_virtio_i2c_t *d = (hs_common_virtio_i2c_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(d->active_ctx.token != 0 &&
       (d->active_ctx.state == VIRTIO_I2C_STATE_WAIT ||
        d->active_ctx.state == VIRTIO_I2C_STATE_DONE) &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_i2c_ctx_clear(d);
    d->priv_generation++;
    d->request_work_pending = 0;
    d->group_failed = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_i2c_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_i2c_t *d = (hs_common_virtio_i2c_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->active_ctx.token != 0 &&
       (d->active_ctx.state == VIRTIO_I2C_STATE_WAIT ||
        d->active_ctx.state == VIRTIO_I2C_STATE_DONE) &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_i2c_ctx_clear(d);
    d->priv_generation++;
    d->request_work_pending = 0;
    d->group_failed = 0;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_loop_internal(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_i2c_t *d = (hs_common_virtio_i2c_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    return hs_common_virtio_i2c_process_locked(d, active);
}

static hs_common_virtio_suspend_result_t hs_common_virtio_i2c_suspend_ready(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_i2c_t *d = (hs_common_virtio_i2c_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(d->active_ctx.state != VIRTIO_I2C_STATE_IDLE)
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(d->backend_copy.suspend != NULL)
    {
        return d->backend_copy.suspend(d, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t hs_common_virtio_i2c_ops_init(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_i2c_t *d = (hs_common_virtio_i2c_t *)dev;
    if(d == NULL || d->backend == NULL || d->backend->xfer == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&d->backend_copy, 0, sizeof(d->backend_copy));
    d->backend_copy = *d->backend;
    d->backend = &d->backend_copy;
    d->next_token = 0;
    d->priv_generation = 0;
    d->request_work_pending = 0;
    d->group_failed = 0;
    d->reserved_flags = 0;
    hs_common_virtio_i2c_ctx_clear(d);
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_i2c_ops_deinit(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_i2c_t *d = (hs_common_virtio_i2c_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->active_ctx.token != 0 &&
       (d->active_ctx.state == VIRTIO_I2C_STATE_WAIT ||
        d->active_ctx.state == VIRTIO_I2C_STATE_DONE) &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_i2c_ctx_clear(d);
    if(d->backend != NULL && d->backend->deinit != NULL)
    {
        d->backend->deinit(d);
    }
}

void hs_common_virtio_i2c_complete_locked(hs_common_virtio_i2c_t *dev, void *ctxp,
        uint64_t token, uint8_t status)
{
    if(dev == NULL || ctxp != (void *)&dev->active_ctx || token == 0)
    {
        return;
    }
    hs_common_virtio_i2c_req_ctx_t *ctx = &dev->active_ctx;
    if(token != ctx->token || ctx->generation != dev->priv_generation ||
       ctx->state != VIRTIO_I2C_STATE_WAIT || !ctx->async_pending || ctx->done)
    {
        return;
    }
    ctx->status = (status == HS_COMMON_VIRTIO_I2C_MSG_OK) ?
            HS_COMMON_VIRTIO_I2C_MSG_OK : HS_COMMON_VIRTIO_I2C_MSG_ERR;
    ctx->done = 1;
    ctx->async_pending = 0;
}

void hs_common_virtio_i2c_complete(hs_common_virtio_i2c_t *dev, void *ctx,
        uint64_t token, uint8_t status)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_i2c_complete_locked(dev, ctx, token, status);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

size_t hs_common_virtio_i2c_get_size(void)
{
    return sizeof(hs_common_virtio_i2c_t);
}

hs_common_virtio_error_t hs_common_virtio_i2c_init(hs_common_virtio_i2c_t *dev,
        const hs_common_virtio_i2c_backend_t *backend,
        const hs_common_virtio_i2c_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_I2C;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 0;
    ops->queue_count_max = 1;
    ops->get_features = hs_common_virtio_i2c_get_features;
    ops->validate_features = hs_common_virtio_i2c_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = NULL;
    ops->config_read = NULL;
    ops->config_write = NULL;
    ops->queue_size_max_get = hs_common_virtio_i2c_queue_size_max_get;
    ops->queue_role_get = hs_common_virtio_i2c_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = hs_common_virtio_i2c_queue_notify;
    ops->queue_reset = hs_common_virtio_i2c_queue_reset;
    ops->suspend_ready = hs_common_virtio_i2c_suspend_ready;
    ops->reset = hs_common_virtio_i2c_reset;
    ops->loop = hs_common_virtio_i2c_loop_internal;
    ops->init = hs_common_virtio_i2c_ops_init;
    ops->deinit = hs_common_virtio_i2c_ops_deinit;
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

void hs_common_virtio_i2c_deinit(hs_common_virtio_i2c_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_i2c_loop(hs_common_virtio_i2c_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void hs_common_virtio_i2c_runtime_init(hs_common_virtio_i2c_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_i2c_runtime_set_io(hs_common_virtio_i2c_runtime_t *runtime,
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

void hs_common_virtio_i2c_runtime_get_io(const hs_common_virtio_i2c_runtime_t *runtime,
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

void hs_common_virtio_i2c_runtime_set_transport_version(hs_common_virtio_i2c_runtime_t *runtime,
        uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_i2c_runtime_get_transport_version(const hs_common_virtio_i2c_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_i2c_buf_init(hs_common_virtio_i2c_buf_t *buf)
{
    if(buf == NULL)
    {
        return;
    }
    memset(buf, 0, sizeof(*buf));
}

void hs_common_virtio_i2c_buf_set_accessor(hs_common_virtio_i2c_buf_t *buf,
        hs_common_virtio_i2c_req_ctx_t *ctx, size_t len,
        bool (*read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (*write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len))
{
    if(buf == NULL)
    {
        return;
    }
    buf->ctx = ctx;
    buf->len = len;
    buf->read = read;
    buf->write = write;
}

void hs_common_virtio_i2c_buf_get_accessor(const hs_common_virtio_i2c_buf_t *buf,
        hs_common_virtio_i2c_req_ctx_t **ctx, size_t *len,
        bool (**read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (**write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len))
{
    if(ctx != NULL)
    {
        *ctx = buf != NULL ? buf->ctx : NULL;
    }
    if(len != NULL)
    {
        *len = buf != NULL ? buf->len : 0u;
    }
    if(read != NULL)
    {
        *read = buf != NULL ? buf->read : NULL;
    }
    if(write != NULL)
    {
        *write = buf != NULL ? buf->write : NULL;
    }
}

void hs_common_virtio_i2c_backend_init(hs_common_virtio_i2c_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_i2c_backend_set_usr(hs_common_virtio_i2c_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_i2c_backend_get_usr(const hs_common_virtio_i2c_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_i2c_backend_set_callbacks(
        hs_common_virtio_i2c_backend_t *backend,
        hs_common_virtio_i2c_backend_result_t (*xfer)(hs_common_virtio_i2c_t *dev,
                uint64_t token, void *ctx, uint16_t addr, uint32_t flags,
                bool is_read, const hs_common_virtio_i2c_buf_t *buf))
{
    if(backend == NULL)
    {
        return;
    }
    backend->xfer = xfer;
}

void hs_common_virtio_i2c_backend_get_callbacks(
        const hs_common_virtio_i2c_backend_t *backend,
        hs_common_virtio_i2c_backend_result_t (**xfer)(hs_common_virtio_i2c_t *dev,
                uint64_t token, void *ctx, uint16_t addr, uint32_t flags,
                bool is_read, const hs_common_virtio_i2c_buf_t *buf))
{
    if(xfer != NULL)
    {
        *xfer = backend != NULL ? backend->xfer : NULL;
    }
}

void hs_common_virtio_i2c_backend_set_lifecycle(
        hs_common_virtio_i2c_backend_t *backend,
        void (*cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_i2c_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_i2c_t *dev))
{
    if(backend == NULL)
    {
        return;
    }
    backend->cancel = cancel;
    backend->suspend = suspend;
    backend->deinit = deinit;
}

void hs_common_virtio_i2c_backend_get_lifecycle(
        const hs_common_virtio_i2c_backend_t *backend,
        void (**cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_i2c_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_i2c_t *dev))
{
    if(cancel != NULL)
    {
        *cancel = backend != NULL ? backend->cancel : NULL;
    }
    if(suspend != NULL)
    {
        *suspend = backend != NULL ? backend->suspend : NULL;
    }
    if(deinit != NULL)
    {
        *deinit = backend != NULL ? backend->deinit : NULL;
    }
}

