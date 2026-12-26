/***************************************************************
 * Name:      virtio_device_irq.c
 * Purpose:   实现virtio设备中断状态与错误收口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_device.h"

uint32_t hs_common_virtio_device_interrupt_status_get_locked(
        const hs_common_virtio_device_t *dev)
{
    return dev != NULL ? (dev->isr & 0x3u) : 0;
}

uint32_t hs_common_virtio_device_interrupt_status_get(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_lock(dev);
    uint32_t v = hs_common_virtio_device_interrupt_status_get_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return v;
}

void hs_common_virtio_device_interrupt_ack_locked(hs_common_virtio_device_t *dev, uint32_t mask)
{
    if(dev == NULL)
    {
        return;
    }
    dev->isr &= ~(mask & 0x3u);
    dev->flags.irq_dirty = 1;
}

void hs_common_virtio_device_interrupt_ack(hs_common_virtio_device_t *dev, uint32_t mask)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_interrupt_ack_locked(dev, mask);
    hs_common_virtio_device_unlock_and_flush(dev);
}

void hs_common_virtio_device_interrupt_raise_locked(hs_common_virtio_device_t *dev, uint32_t bits)
{
    if(dev == NULL)
    {
        return;
    }
    dev->isr |= (bits & 0x3u);
    dev->flags.irq_dirty = 1;
}

void hs_common_virtio_device_irq_flush_prepare_locked(hs_common_virtio_device_t *dev,
        bool *changed, bool *level)
{
    if(changed != NULL)
    {
        *changed = false;
    }
    if(level != NULL)
    {
        *level = false;
    }
    if(dev == NULL)
    {
        return;
    }
    bool lvl = dev->isr != 0;
    bool now_changed = lvl != (dev->flags.irq_line != 0);
    if(now_changed)
    {
        dev->flags.irq_line = lvl ? 1u : 0u;
    }
    dev->flags.irq_dirty = 0;
    if(changed != NULL)
    {
        *changed = now_changed;
    }
    if(level != NULL)
    {
        *level = lvl;
    }
}

void hs_common_virtio_device_irq_flush(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
}

hs_common_virtio_error_t hs_common_virtio_device_needs_reset_locked(
        hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if((dev->status & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    dev->status |= HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET;
    if((dev->status & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0)
    {
        dev->config_generation++;
        dev->isr |= 0x2u;
        dev->flags.irq_dirty = 1;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_needs_reset(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_needs_reset_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

void hs_common_virtio_device_queue_error_locked(hs_common_virtio_device_t *dev,
        hs_common_virtio_queue_t *queue)
{
    if(queue != NULL)
    {
        queue->flags.broken = 1;
    }
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_needs_reset_locked(dev);
}
