/***************************************************************
 * Name:      virtio_mmio_regs.c
 * Purpose:   实现virtio MMIO现代公共控制寄存器
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio.h"

static bool hs_common_virtio_mmio_regs_selected_queue_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t **q_out)
{
    if(q_out != NULL)
    {
        *q_out = NULL;
    }
    if(mmio == NULL || mmio->dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    uint32_t index = mmio->queue_sel;
    if(index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return false;
    }
    hs_common_virtio_device_queue_refresh_locked(dev, index);
    hs_common_virtio_queue_t *q = &dev->queues[index];
    if(q_out != NULL)
    {
        *q_out = q;
    }
    return index < dev->queue_count_max && q->size_max > 0 && q->role != 0;
}

static bool hs_common_virtio_mmio_regs_queue_reset_supported_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q, bool avail)
{
    if(mmio == NULL || mmio->dev == NULL || !avail || q == NULL || q->size_max == 0 || q->role == 0)
    {
        return false;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    if(!hs_common_virtio_device_feature_negotiated_locked(dev,
            HS_COMMON_VIRTIO_F_RING_RESET))
    {
        return false;
    }
    if(dev->flags.resetting || dev->flags.suspended ||
       dev->flags.suspend_pending || dev->flags.resume_pending)
    {
        return false;
    }
    return true;
}

uint32_t hs_common_virtio_mmio_regs_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    switch(offset)
    {
    case 0x000u:
        return HS_COMMON_VIRTIO_MAGIC_VALUE;
    case 0x004u:
        return mmio->version;
    case 0x008u:
        return (uint32_t)dev->device_id;
    case 0x00cu:
        return dev->vendor_id;
    case 0x010u:
        if(mmio->device_features_sel < HS_COMMON_VIRTIO_FEATURE_WORDS)
        {
            return dev->host_features.word[mmio->device_features_sel];
        }
        return 0;
    case 0x034u:
    {
        hs_common_virtio_queue_t *q = NULL;
        bool avail = hs_common_virtio_mmio_regs_selected_queue_locked(mmio, &q);
        return (avail && q != NULL) ? q->size_max : 0;
    }
    case 0x044u:
    {
        hs_common_virtio_queue_t *q = NULL;
        bool avail = hs_common_virtio_mmio_regs_selected_queue_locked(mmio, &q);
        return (avail && q != NULL && q->flags.ready) ? 1u : 0u;
    }
    case 0x060u:
        return hs_common_virtio_device_interrupt_status_get_locked(dev);
    case 0x070u:
        return (uint32_t)dev->status;
    case 0x0b0u:
    case 0x0b4u:
    case 0x0b8u:
    case 0x0bcu:
        return hs_common_virtio_mmio_shm_reg_read_locked(mmio, offset);
    case 0x0c0u:
    {
        hs_common_virtio_queue_t *q = NULL;
        bool avail = hs_common_virtio_mmio_regs_selected_queue_locked(mmio, &q);
        if(!hs_common_virtio_mmio_regs_queue_reset_supported_locked(mmio, q, avail))
        {
            return 0;
        }
        return q->flags.resetting ? 1u : 0u;
    }
    case 0x0fcu:
        return dev->config_generation;
    default:
        return 0;
    }
}

void hs_common_virtio_mmio_regs_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint32_t data)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    if(!hs_common_virtio_device_config_update_allowed_locked(dev))
    {
        if(offset == 0x064u)
        {
            hs_common_virtio_device_interrupt_ack_locked(dev, data);
        }
        else if(offset == 0x070u)
        {
            if(data == 0)
            {
                hs_common_virtio_mmio_reset_status_zero_locked(mmio);
            }
            else
            {
                (void)hs_common_virtio_device_status_write_locked(dev, (uint8_t)(data & 0xffu));
            }
        }
        return;
    }
    switch(offset)
    {
    case 0x014u:
        mmio->device_features_sel = data;
        break;
    case 0x020u:
        (void)hs_common_virtio_device_driver_features_write_locked(dev,
                mmio->driver_features_sel, data);
        break;
    case 0x024u:
        mmio->driver_features_sel = data;
        break;
    case 0x030u:
        if(data <= 0xffffu)
        {
            mmio->queue_sel = data;
        }
        break;
    case 0x038u:
    {
        hs_common_virtio_queue_t *q = NULL;
        bool avail = hs_common_virtio_mmio_regs_selected_queue_locked(mmio, &q);
        if(avail && q != NULL && !q->flags.ready && !q->flags.resetting)
        {
            (void)hs_common_virtio_queue_set_size_locked(q, data);
        }
    }
    break;
    case 0x044u:
    {
        hs_common_virtio_queue_t *q = NULL;
        bool avail = hs_common_virtio_mmio_regs_selected_queue_locked(mmio, &q);
        if(avail && q != NULL)
        {
            if(data == 0)
            {
                hs_common_virtio_queue_disable_locked(q);
            }
            else
            {
                (void)hs_common_virtio_queue_enable_locked(q);
            }
        }
    }
    break;
    case 0x050u:
        hs_common_virtio_device_queue_notify_locked(dev, data);
        break;
    case 0x064u:
        hs_common_virtio_device_interrupt_ack_locked(dev, data);
        break;
    case 0x070u:
        if(data == 0)
        {
            hs_common_virtio_mmio_reset_status_zero_locked(mmio);
        }
        else
        {
            (void)hs_common_virtio_device_status_write_locked(dev, (uint8_t)(data & 0xffu));
        }
        break;
    case 0x080u:
    case 0x084u:
    case 0x090u:
    case 0x094u:
    case 0x0a0u:
    case 0x0a4u:
    {
        hs_common_virtio_queue_t *q = NULL;
        bool avail = hs_common_virtio_mmio_regs_selected_queue_locked(mmio, &q);
        if(!avail || q == NULL || q->flags.ready || q->flags.resetting)
        {
            break;
        }
        if(offset == 0x080u)
        {
            (void)hs_common_virtio_queue_set_desc_low_locked(q, data);
        }
        else if(offset == 0x084u)
        {
            (void)hs_common_virtio_queue_set_desc_high_locked(q, data);
        }
        else if(offset == 0x090u)
        {
            (void)hs_common_virtio_queue_set_driver_low_locked(q, data);
        }
        else if(offset == 0x094u)
        {
            (void)hs_common_virtio_queue_set_driver_high_locked(q, data);
        }
        else if(offset == 0x0a0u)
        {
            (void)hs_common_virtio_queue_set_device_low_locked(q, data);
        }
        else
        {
            (void)hs_common_virtio_queue_set_device_high_locked(q, data);
        }
    }
    break;
    case 0x0acu:
        hs_common_virtio_mmio_shm_sel_write_locked(mmio, data);
        break;
    case 0x0c0u:
    {
        if((data & 1u) == 0)
        {
            break;
        }
        hs_common_virtio_queue_t *q = NULL;
        bool avail = hs_common_virtio_mmio_regs_selected_queue_locked(mmio, &q);
        if(!hs_common_virtio_mmio_regs_queue_reset_supported_locked(mmio, q, avail))
        {
            break;
        }
        hs_common_virtio_mmio_queue_reset_write_locked(mmio, q);
    }
    break;
    default:
        break;
    }
}
