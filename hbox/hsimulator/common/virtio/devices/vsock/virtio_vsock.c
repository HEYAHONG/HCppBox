/***************************************************************
 * Name:      virtio_vsock.c
 * Purpose:   实现virtio-vsock设备包装与初始化
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_vsock_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_vsock_ops_init_cb(void *usr)
{
    hs_common_virtio_vsock_t *dev = (hs_common_virtio_vsock_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->backend_copy = *dev->backend;
    dev->backend = &dev->backend_copy;
    dev->params = dev->backend_copy.params;
    hs_common_virtio_vsock_params_t *p = &dev->params;
    if(!virtio_vsock_cid_valid(p->guest_cid))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((p->features & ~0x7u) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t caps = dev->backend_copy.caps;
    if((p->features & (1u << HS_COMMON_VIRTIO_VSOCK_F_STREAM)) != 0 &&
       (caps & HS_COMMON_VIRTIO_VSOCK_CAP_STREAM) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((p->features & (1u << HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET)) != 0 &&
       (caps & HS_COMMON_VIRTIO_VSOCK_CAP_SEQPACKET) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(p->max_conns > HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->guest_cid = p->guest_cid;
    dev->max_conns = p->max_conns == 0 ? HS_COMMON_VIRTIO_VSOCK_MAX_CONNS : p->max_conns;
    dev->buf_alloc = p->buf_alloc == 0 ? HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC : p->buf_alloc;
    dev->next_token = 0;
    dev->next_generation = 0;
    dev->next_backend_id = 0;
    dev->transport_reset_pending = 0;
    dev->pending_cid_set_valid = 0;
    dev->pending_transport_reset_valid = 0;
    dev->pending_cid_set_value = 0;
    dev->pending_transport_reset_cid = 0;
    dev->drain_for_suspend = 0;
    dev->suspend_failed = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_vsock_ops_deinit_cb(void *usr)
{
    hs_common_virtio_vsock_t *dev = (hs_common_virtio_vsock_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t off = 0; off < dev->tx_count; off++)
    {
        uint32_t idx = (dev->tx_head + off) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
        hs_common_virtio_vsock_tx_slot_t *s = &dev->tx_pool[idx];
        if(s->token != 0 && dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev->backend_copy.usr, s->token, s);
        }
        s->token = 0;
    }
    if(dev->backend_copy.stop != NULL)
    {
        dev->backend_copy.stop(dev->backend_copy.usr);
    }
}

size_t hs_common_virtio_vsock_get_size(void)
{
    return sizeof(hs_common_virtio_vsock_t);
}

hs_common_virtio_error_t hs_common_virtio_vsock_init(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_backend_t *backend,
        const hs_common_virtio_vsock_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_VSOCK;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 8u;
    ops->queue_count_max = 3u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_vsock_get_features_cb;
    ops->validate_features = virtio_vsock_validate_features_cb;
    ops->features_commit = NULL;
    ops->config_size_get = virtio_vsock_config_size_cb;
    ops->config_read = virtio_vsock_config_read_cb;
    ops->config_write = virtio_vsock_config_write_cb;
    ops->queue_size_max_get = virtio_vsock_queue_size_max_get_cb;
    ops->queue_role_get = virtio_vsock_queue_role_get_cb;
    ops->queue_notify = virtio_vsock_queue_notify_cb;
    ops->queue_reset = virtio_vsock_queue_reset_cb;
    ops->suspend_ready = virtio_vsock_suspend_ready_cb;
    ops->reset = virtio_vsock_reset_cb;
    ops->loop = virtio_vsock_loop_cb;
    ops->init = virtio_vsock_ops_init_cb;
    ops->deinit = virtio_vsock_ops_deinit_cb;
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

void hs_common_virtio_vsock_deinit(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_vsock_loop(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}
