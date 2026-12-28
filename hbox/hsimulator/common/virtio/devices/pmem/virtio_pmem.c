/***************************************************************
 * Name:      virtio_pmem.c
 * Purpose:   实现virtio-pmem设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_pmem.h"
#include <string.h>

#define VIRTIO_PMEM_STATE_IDLE 0u
#define VIRTIO_PMEM_STATE_WAIT 1u

void hs_common_virtio_pmem_backend_set_shmem_supported(
        hs_common_virtio_pmem_backend_t *backend, bool supported)
{
    if(backend != NULL)
    {
        backend->shmem_supported = supported ? 1u : 0u;
    }
}

bool hs_common_virtio_pmem_backend_get_shmem_supported(
        const hs_common_virtio_pmem_backend_t *backend)
{
    return backend != NULL && backend->shmem_supported != 0;
}

static void hs_common_virtio_pmem_ctx_clear(hs_common_virtio_pmem_req_ctx_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->state = VIRTIO_PMEM_STATE_IDLE;
}

static uint64_t hs_common_virtio_pmem_next_token(hs_common_virtio_pmem_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_complete_chain_locked(
        hs_common_virtio_pmem_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t ret, bool write_ret)
{
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    uint32_t used_len = 0;
    bool has_write = false;
    if(write_ret && chain->writable_len >= 4)
    {
        uint8_t buf[4];
        hs_common_virtio_encode_u32(buf, ret, false);
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, 0, buf, sizeof(buf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 4;
        has_write = true;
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

static hs_common_virtio_error_t hs_common_virtio_pmem_finish_active_locked(
        hs_common_virtio_pmem_t *dev)
{
    do
    {
        if(dev->active_ctx.state != VIRTIO_PMEM_STATE_WAIT || !dev->active_ctx.done)
        {
            break;
        }
        hs_common_virtio_chain_t chain = dev->active_ctx.chain;
        uint32_t ret = dev->active_ctx.ret;
        uint32_t used_len = dev->active_ctx.used_len;
        bool has_write = dev->active_ctx.has_write != 0;
        bool write_ret = used_len >= 4;
        if(write_ret && chain.writable_len >= 4)
        {
            uint8_t buf[4];
            hs_common_virtio_encode_u32(buf, ret, false);
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                    &dev->base.mem, 0, buf, sizeof(buf), NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        else
        {
            used_len = 0;
            has_write = false;
        }
        hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0);
        if(q == NULL)
        {
            return HS_COMMON_VIRTIO_ERR_STATE;
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id;
        c.len = used_len;
        c.ndescs = chain.ndescs;
        c.seq = chain.seq;
        c.has_write = has_write ? 1u : 0u;
        hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_virtio_pmem_ctx_clear(&dev->active_ctx);
    } while(false);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_handle_chain_locked(
        hs_common_virtio_pmem_t *dev, const hs_common_virtio_chain_t *chain)
{
    uint64_t in_len = chain->writable_len;
    uint64_t out_len = chain->readable_len;
    if(out_len < 4)
    {
        if(in_len >= 4)
        {
            return hs_common_virtio_pmem_complete_chain_locked(dev, chain, 0xffffffffu, true);
        }
        return hs_common_virtio_pmem_complete_chain_locked(dev, chain, 0, false);
    }
    if(in_len < 4)
    {
        return hs_common_virtio_pmem_complete_chain_locked(dev, chain, 0, false);
    }
    uint8_t type_buf[4] = { 0, 0, 0, 0 };
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
            &dev->base.mem, 0, type_buf, sizeof(type_buf), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t type = hs_common_virtio_decode_u32(type_buf, false);
    if(type != 0)
    {
        return hs_common_virtio_pmem_complete_chain_locked(dev, chain, 0xffffffffu, true);
    }
    uint64_t token = hs_common_virtio_pmem_next_token(dev);
    hs_common_virtio_pmem_ctx_clear(&dev->active_ctx);
    dev->active_ctx.chain = *chain;
    dev->active_ctx.token = token;
    dev->active_ctx.generation = dev->priv_generation;
    dev->active_ctx.state = VIRTIO_PMEM_STATE_WAIT;
    dev->active_ctx.used_len = 4;
    dev->active_ctx.has_write = 1;
    dev->active_ctx.async_pending = 0;
    dev->active_ctx.done = 0;
    dev->active_ctx.ret = 0xffffffffu;
    hs_common_virtio_pmem_backend_result_t res =
        dev->backend_copy.flush(dev, token, &dev->active_ctx);
    if(res == HS_COMMON_VIRTIO_PMEM_BACKEND_PENDING)
    {
        dev->active_ctx.async_pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    dev->active_ctx.ret = (res == HS_COMMON_VIRTIO_PMEM_BACKEND_OK) ? 0u : 0xffffffffu;
    dev->active_ctx.done = 1;
    dev->active_ctx.state = VIRTIO_PMEM_STATE_WAIT;
    return hs_common_virtio_pmem_finish_active_locked(dev);
}

static hs_common_virtio_error_t hs_common_virtio_pmem_process_active_locked(
        hs_common_virtio_pmem_t *dev, bool active)
{
    hs_common_virtio_error_t err = hs_common_virtio_pmem_finish_active_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    while(dev->active_ctx.state == VIRTIO_PMEM_STATE_IDLE)
    {
        hs_common_virtio_chain_t chain;
        err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_pmem_handle_chain_locked(dev, &chain);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(dev->active_ctx.state == VIRTIO_PMEM_STATE_WAIT)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_get_features(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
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
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d != NULL && d->backend_copy.shmem_supported &&
       hs_common_virtio_device_transport_version_get_locked(dev) !=
               HS_COMMON_VIRTIO_MMIO_VERSION_1)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_validate_features(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_pmem_features_commit(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return;
    }
    bool new_value = hs_common_virtio_device_feature_negotiated_locked(dev,
            HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION);
    bool old_value = d->shmem_negotiated != 0;
    if(new_value == old_value)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(dev))
    {
        return;
    }
    d->shmem_negotiated = new_value ? 1u : 0u;
    if(hs_common_virtio_device_config_generation_bump_locked(dev) != HS_COMMON_VIRTIO_OK)
    {
        d->shmem_negotiated = old_value ? 1u : 0u;
    }
}

static uint32_t hs_common_virtio_pmem_config_size_get(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return 16u;
}

static bool hs_common_virtio_pmem_config_read(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL || buf == NULL || offset > 16u || len > 16u - offset)
    {
        return false;
    }
    uint8_t snap[16];
    memset(snap, 0, sizeof(snap));
    uint64_t start = 0;
    uint64_t size = 0;
    if(d->shmem_negotiated == 0)
    {
        start = d->backend_copy.start;
        size = d->backend_copy.size;
    }
    hs_common_virtio_encode_u64(snap, start, legacy_native);
    hs_common_virtio_encode_u64(snap + 8, size, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

static bool hs_common_virtio_pmem_config_write(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}

static uint32_t hs_common_virtio_pmem_queue_size_max_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? HS_COMMON_VIRTIO_PMEM_REQ_VQ_SIZE_MAX : 0u;
}

static uint32_t hs_common_virtio_pmem_queue_role_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? 1u : 0u;
}

static bool hs_common_virtio_pmem_get_shm_region(hs_common_virtio_device_t *dev, uint32_t shmid,
        uint64_t *base_out, uint64_t *length_out)
{
    (void)dev;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL || dev == NULL || base_out == NULL || length_out == NULL)
    {
        return false;
    }
    if(hs_common_virtio_device_transport_version_get_locked(dev) ==
       HS_COMMON_VIRTIO_MMIO_VERSION_1)
    {
        return false;
    }
    if(!d->backend_copy.shmem_supported || shmid != 0)
    {
        return false;
    }
    *base_out = d->backend_copy.start;
    *length_out = d->backend_copy.size;
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_queue_notify(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev;
    (void)notify;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    d->request_work_pending = 1;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_queue_reset(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    (void)dev;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(d->active_ctx.token != 0 && d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_pmem_ctx_clear(&d->active_ctx);
    d->priv_generation++;
    d->request_work_pending = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_pmem_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->active_ctx.token != 0 && d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_pmem_ctx_clear(&d->active_ctx);
    d->priv_generation++;
    d->request_work_pending = 0;
    d->shmem_negotiated = 0;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_loop_internal(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    return hs_common_virtio_pmem_process_active_locked(d, active);
}

static hs_common_virtio_suspend_result_t hs_common_virtio_pmem_suspend_ready(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(d->active_ctx.state != VIRTIO_PMEM_STATE_IDLE)
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(d->backend_copy.suspend != NULL)
    {
        return d->backend_copy.suspend(d, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t hs_common_virtio_pmem_ops_init(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL || d->backend == NULL ||
       d->backend->flush == NULL || d->backend->size == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&d->backend_copy, 0, sizeof(d->backend_copy));
    d->backend_copy = *d->backend;
    d->backend = &d->backend_copy;
    d->next_token = 0;
    d->priv_generation = 0;
    d->request_work_pending = 0;
    d->shmem_negotiated = 0;
    d->reserved_flags = 0;
    hs_common_virtio_pmem_ctx_clear(&d->active_ctx);
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_pmem_ops_deinit(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_pmem_t *d = (hs_common_virtio_pmem_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->active_ctx.token != 0 && d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_pmem_ctx_clear(&d->active_ctx);
    if(d->backend != NULL && d->backend->deinit != NULL)
    {
        d->backend->deinit(d);
    }
}

void hs_common_virtio_pmem_flush_complete_locked(hs_common_virtio_pmem_t *dev,
        void *ctxp, uint64_t token, bool ok)
{
    if(dev == NULL || ctxp != (void *)&dev->active_ctx || token == 0 ||
       token != dev->active_ctx.token ||
       dev->active_ctx.generation != dev->priv_generation ||
       dev->active_ctx.state != VIRTIO_PMEM_STATE_WAIT ||
       !dev->active_ctx.async_pending || dev->active_ctx.done)
    {
        return;
    }
    dev->active_ctx.ret = ok ? 0u : 0xffffffffu;
    dev->active_ctx.done = 1;
    dev->active_ctx.async_pending = 0;
}

void hs_common_virtio_pmem_flush_complete(hs_common_virtio_pmem_t *dev,
        void *ctx, uint64_t token, bool ok)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_pmem_flush_complete_locked(dev, ctx, token, ok);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

size_t hs_common_virtio_pmem_get_size(void)
{
    return sizeof(hs_common_virtio_pmem_t);
}

hs_common_virtio_error_t hs_common_virtio_pmem_init(hs_common_virtio_pmem_t *dev,
        const hs_common_virtio_pmem_backend_t *backend,
        const hs_common_virtio_pmem_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_PMEM;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 16;
    ops->queue_count_max = 1;
    ops->get_features = hs_common_virtio_pmem_get_features;
    ops->validate_features = hs_common_virtio_pmem_validate_features;
    ops->features_commit = hs_common_virtio_pmem_features_commit;
    ops->config_size_get = hs_common_virtio_pmem_config_size_get;
    ops->config_read = hs_common_virtio_pmem_config_read;
    ops->config_write = hs_common_virtio_pmem_config_write;
    ops->queue_size_max_get = hs_common_virtio_pmem_queue_size_max_get;
    ops->queue_role_get = hs_common_virtio_pmem_queue_role_get;
    ops->get_shm_region = hs_common_virtio_pmem_get_shm_region;
    ops->queue_notify = hs_common_virtio_pmem_queue_notify;
    ops->queue_reset = hs_common_virtio_pmem_queue_reset;
    ops->suspend_ready = hs_common_virtio_pmem_suspend_ready;
    ops->reset = hs_common_virtio_pmem_reset;
    ops->loop = hs_common_virtio_pmem_loop_internal;
    ops->init = hs_common_virtio_pmem_ops_init;
    ops->deinit = hs_common_virtio_pmem_ops_deinit;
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

void hs_common_virtio_pmem_deinit(hs_common_virtio_pmem_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_pmem_loop(hs_common_virtio_pmem_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void hs_common_virtio_pmem_runtime_init(hs_common_virtio_pmem_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_pmem_runtime_set_io(hs_common_virtio_pmem_runtime_t *runtime,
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

void hs_common_virtio_pmem_runtime_get_io(const hs_common_virtio_pmem_runtime_t *runtime,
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

void hs_common_virtio_pmem_runtime_set_transport_version(hs_common_virtio_pmem_runtime_t *runtime,
        uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_pmem_runtime_get_transport_version(const hs_common_virtio_pmem_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_pmem_backend_init(hs_common_virtio_pmem_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_pmem_backend_set_usr(hs_common_virtio_pmem_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_pmem_backend_get_usr(
        const hs_common_virtio_pmem_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_pmem_backend_set_region(hs_common_virtio_pmem_backend_t *backend,
        uint64_t start, uint64_t size)
{
    if(backend == NULL)
    {
        return;
    }
    backend->start = start;
    backend->size = size;
}

void hs_common_virtio_pmem_backend_get_region(
        const hs_common_virtio_pmem_backend_t *backend, uint64_t *start, uint64_t *size)
{
    if(start != NULL)
    {
        *start = backend != NULL ? backend->start : 0u;
    }
    if(size != NULL)
    {
        *size = backend != NULL ? backend->size : 0u;
    }
}

void hs_common_virtio_pmem_backend_set_callbacks(
        hs_common_virtio_pmem_backend_t *backend,
        hs_common_virtio_pmem_backend_result_t (*flush)(hs_common_virtio_pmem_t *dev,
                uint64_t token, void *ctx))
{
    if(backend == NULL)
    {
        return;
    }
    backend->flush = flush;
}

void hs_common_virtio_pmem_backend_get_callbacks(
        const hs_common_virtio_pmem_backend_t *backend,
        hs_common_virtio_pmem_backend_result_t (**flush)(hs_common_virtio_pmem_t *dev,
                uint64_t token, void *ctx))
{
    if(flush != NULL)
    {
        *flush = backend != NULL ? backend->flush : NULL;
    }
}

void hs_common_virtio_pmem_backend_set_lifecycle(
        hs_common_virtio_pmem_backend_t *backend,
        void (*cancel)(hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_pmem_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_pmem_t *dev))
{
    if(backend == NULL)
    {
        return;
    }
    backend->cancel = cancel;
    backend->suspend = suspend;
    backend->deinit = deinit;
}

void hs_common_virtio_pmem_backend_get_lifecycle(
        const hs_common_virtio_pmem_backend_t *backend,
        void (**cancel)(hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_pmem_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_pmem_t *dev))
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

