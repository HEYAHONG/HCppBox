/***************************************************************
 * Name:      virtio_mmio_v1.c
 * Purpose:   实现virtio MMIO Version 1 legacy
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio_v1.h"
#include <string.h>

static bool hs_common_virtio_mmio_v1_selected_queue_locked(hs_common_virtio_mmio_t *mmio,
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

uint32_t hs_common_virtio_mmio_v1_read_locked(hs_common_virtio_mmio_t *mmio,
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
        return mmio->host_features_sel == 0 ? dev->host_features.word[0] : 0;
    case 0x034u:
    {
        hs_common_virtio_queue_t *q = NULL;
        if(hs_common_virtio_mmio_v1_selected_queue_locked(mmio, &q) && q->legacy_pfn == 0)
        {
            return q->size_max;
        }
        return 0;
    }
    case 0x040u:
    {
        hs_common_virtio_queue_t *q = NULL;
        if(hs_common_virtio_mmio_v1_selected_queue_locked(mmio, &q))
        {
            return q->legacy_pfn;
        }
        return 0;
    }
    case 0x060u:
        return hs_common_virtio_device_interrupt_status_get_locked(dev);
    case 0x070u:
        return (uint32_t)dev->status;
    default:
        return 0;
    }
}

void hs_common_virtio_mmio_v1_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint32_t data)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    switch(offset)
    {
    case 0x014u:
        mmio->host_features_sel = data;
        break;
    case 0x020u:
    {
        if(mmio->guest_features_sel == 0)
        {
            dev->guest_features.word[0] = data & dev->host_features.word[0];
            for(uint32_t i = 1; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
            {
                dev->guest_features.word[i] = 0;
            }
            if(dev->ops != NULL && dev->ops->features_commit != NULL)
            {
                dev->ops->features_commit(dev, true);
            }
            hs_common_virtio_device_queues_refresh_locked(dev);
        }
    }
    break;
    case 0x024u:
        mmio->guest_features_sel = data;
        break;
    case 0x028u:
        if(data != 0 && hs_common_virtio_is_power_of_two(data))
        {
            mmio->guest_page_size = data;
        }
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
        if(hs_common_virtio_mmio_v1_selected_queue_locked(mmio, &q) &&
           q->legacy_pfn == 0 && data >= 1u && data <= q->size_max &&
           hs_common_virtio_is_power_of_two(data))
        {
            q->size = data;
            q->flags.legacy = 1;
            q->flags.packed = 0;
        }
    }
    break;
    case 0x03cu:
    {
        hs_common_virtio_queue_t *q = NULL;
        if(hs_common_virtio_mmio_v1_selected_queue_locked(mmio, &q) && q->legacy_pfn == 0)
        {
            if(data == 0)
            {
                q->legacy_align = 0;
            }
            else if(hs_common_virtio_is_power_of_two(data) && data >= 4u)
            {
                q->legacy_align = data;
            }
        }
    }
    break;
    case 0x040u:
    {
        hs_common_virtio_queue_t *q = NULL;
        if(hs_common_virtio_mmio_v1_selected_queue_locked(mmio, &q))
        {
            if(data == 0)
            {
                (void)hs_common_virtio_queue_reset_with_hook_locked(dev, q);
            }
            else
            {
                (void)hs_common_virtio_queue_legacy_activate_locked(q, data,
                        mmio->guest_page_size);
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
            hs_common_virtio_mmio_v1_status_zero_locked(mmio);
        }
        else
        {
            (void)hs_common_virtio_device_status_write_locked(dev, (uint8_t)(data & 0xffu));
        }
        break;
    default:
        break;
    }
}

void hs_common_virtio_mmio_v1_status_zero_locked(hs_common_virtio_mmio_t *mmio)
{
    hs_common_virtio_mmio_reset_sync_locked(mmio);
}
