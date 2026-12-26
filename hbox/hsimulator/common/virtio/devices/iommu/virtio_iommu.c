/***************************************************************
 * Name:      virtio_iommu.c
 * Purpose:   实现virtio-iommu设备包装、初始化与调度
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_iommu_internal.h"
#include <string.h>

uint64_t virtio_iommu_next_token_locked(hs_common_virtio_iommu_t *dev)
{
    do
    {
        dev->next_token++;
        if(dev->next_token == 0)
        {
            dev->next_token = 1;
        }
    } while(dev->next_token == 0);
    return dev->next_token;
}

void virtio_iommu_reset_state_locked(hs_common_virtio_iommu_t *dev, bool cancel_backend)
{
    if(dev == NULL)
    {
        return;
    }
    virtio_iommu_request_cancel_locked(dev);
    if(cancel_backend && dev->backend != NULL && dev->backend->reset != NULL)
    {
        dev->backend->reset(dev->backend->usr);
    }
    memset(dev->endpoints, 0, sizeof(dev->endpoints));
    memset(dev->domains, 0, sizeof(dev->domains));
    memset(dev->mappings, 0, sizeof(dev->mappings));
    virtio_iommu_fault_clear_locked(dev);
    dev->pending_initial_bypass_valid = 0;
    dev->pending_initial_bypass = 0;
}

hs_common_virtio_error_t virtio_iommu_ops_init_cb(void *usr)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_iommu_backend_t *b = dev->backend;
    dev->caps = b->caps;
    if(b->get_caps != NULL)
    {
        hs_common_virtio_iommu_caps_t tmp = dev->caps;
        int ret = b->get_caps(b->usr, &tmp);
        if(ret < 0)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        if(ret == 0)
        {
            dev->caps = tmp;
        }
    }
    if(dev->caps.page_size_mask == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->caps.input_range_valid != 0 &&
       dev->caps.input_start > dev->caps.input_end)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->caps.domain_range_valid != 0 &&
       dev->caps.domain_start > dev->caps.domain_end)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->caps.initial_bypass > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->caps.bypass_config != 0)
    {
        dev->caps.bypass = 0;
    }
    if(dev->caps.probe != 0)
    {
        if(dev->caps.probe_size == 0 ||
           dev->caps.probe_size > HS_COMMON_VIRTIO_IOMMU_MAX_PROBE_SIZE ||
           (dev->caps.probe_size % 4u) != 0)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    if(b->requestq_size < 1u ||
       b->requestq_size > HS_COMMON_VIRTIO_IOMMU_MAX_QUEUE_SIZE ||
       b->requestq_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX ||
       b->eventq_size < 1u ||
       b->eventq_size > HS_COMMON_VIRTIO_IOMMU_MAX_QUEUE_SIZE ||
       b->eventq_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->requestq_size = b->requestq_size;
    dev->eventq_size = b->eventq_size;
    dev->initial_bypass = dev->caps.initial_bypass & 1u;
    dev->bypass = dev->caps.bypass_config != 0 ? dev->initial_bypass : 0;
    dev->pending_initial_bypass_valid = 0;
    dev->pending_initial_bypass = 0;
    memset(dev->endpoints, 0, sizeof(dev->endpoints));
    memset(dev->domains, 0, sizeof(dev->domains));
    memset(dev->mappings, 0, sizeof(dev->mappings));
    memset(&dev->request, 0, sizeof(dev->request));
    dev->request.dev = dev;
    virtio_iommu_fault_clear_locked(dev);
    dev->next_token = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_iommu_ops_deinit_cb(void *usr)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_iommu_reset_state_locked(dev, true);
}

size_t hs_common_virtio_iommu_get_size(void)
{
    return sizeof(hs_common_virtio_iommu_t);
}

hs_common_virtio_error_t hs_common_virtio_iommu_init(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_backend_t *backend,
        const hs_common_virtio_iommu_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    dev->request.dev = dev;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_IOMMU;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 40u;
    ops->queue_count_max = 2u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_iommu_get_features_cb;
    ops->validate_features = virtio_iommu_validate_features_cb;
    ops->features_commit = virtio_iommu_features_commit_cb;
    ops->config_size_get = virtio_iommu_config_size_cb;
    ops->config_read = virtio_iommu_config_read_cb;
    ops->config_write = virtio_iommu_config_write_cb;
    ops->queue_size_max_get = virtio_iommu_queue_size_max_get_cb;
    ops->queue_role_get = virtio_iommu_queue_role_get_cb;
    ops->queue_notify = virtio_iommu_queue_notify_cb;
    ops->queue_reset = virtio_iommu_queue_reset_cb;
    ops->reset = virtio_iommu_reset_cb;
    ops->loop = virtio_iommu_loop_cb;
    ops->init = virtio_iommu_ops_init_cb;
    ops->deinit = virtio_iommu_ops_deinit_cb;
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

void hs_common_virtio_iommu_deinit(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_iommu_loop(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void virtio_iommu_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_iommu_reset_state_locked(dev, true);
}

hs_common_virtio_error_t virtio_iommu_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    if(dev == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        virtio_iommu_request_cancel_locked(dev);
    }
    else
    {
        virtio_iommu_fault_clear_locked(dev);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_iommu_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    if(dev == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        return virtio_iommu_process_requestq_locked(dev);
    }
    return virtio_iommu_fault_send_locked(dev);
}

static void virtio_iommu_completion_cb(void *poll_ctx, uint64_t token,
        void *req_ctx, int status)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)poll_ctx;
    if(dev == NULL || token == 0)
    {
        return;
    }
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    if(slot->active && slot->pending && slot->token == token &&
       req_ctx == (void *)slot && !slot->completion_ready)
    {
        slot->completion_status = status;
        slot->completion_ready = 1;
    }
}

hs_common_virtio_error_t virtio_iommu_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    (void)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(&dev->base) &&
                  hs_common_virtio_device_config_update_allowed_locked(&dev->base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(&dev->base);
    if(active)
    {
        virtio_iommu_apply_pending_bypass_locked(dev);
    }
    if(dev->request.active && dev->request.pending &&
       (active || drain) && dev->backend != NULL &&
       dev->backend->poll_completions != NULL)
    {
        hs_common_virtio_queue_t *q0 =
                hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
        if(q0 != NULL && hs_common_virtio_queue_is_ready_locked(q0) &&
           !hs_common_virtio_queue_is_resetting_locked(q0))
        {
            (void)dev->backend->poll_completions(dev->backend->usr,
                    virtio_iommu_completion_cb, dev, 8u);
        }
    }
    if(dev->request.active && dev->request.pending &&
       dev->request.completion_ready)
    {
        int status = dev->request.completion_status;
        dev->request.completion_ready = 0;
        hs_common_virtio_error_t err =
                virtio_iommu_request_handle_completion_locked(dev, status);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    virtio_iommu_fault_poll_locked(dev);
    hs_common_virtio_error_t err = virtio_iommu_fault_send_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_iommu_process_requestq_locked(dev);
}

void hs_common_virtio_iommu_system_reset_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    virtio_iommu_reset_state_locked(dev, true);
    uint32_t desired = dev->initial_bypass & 1u;
    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        if((dev->bypass & 1u) != desired)
        {
            uint32_t old = dev->bypass;
            dev->bypass = desired;
            if(hs_common_virtio_device_config_generation_bump_locked(&dev->base) ==
               HS_COMMON_VIRTIO_OK)
            {
                dev->pending_initial_bypass_valid = 0;
            }
            else
            {
                dev->bypass = old;
                dev->pending_initial_bypass_valid = 1;
                dev->pending_initial_bypass = desired ? 1u : 0u;
            }
        }
        else
        {
            dev->pending_initial_bypass_valid = 0;
        }
    }
    else
    {
        dev->pending_initial_bypass_valid = 1;
        dev->pending_initial_bypass = desired ? 1u : 0u;
    }
}

void hs_common_virtio_iommu_system_reset(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_iommu_system_reset_locked(dev);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}
