/***************************************************************
 * Name:      virtio_queue_config.c
 * Purpose:   实现virtio队列配置与管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_queue.h"
#include "virtio_split.h"
#include "virtio_packed.h"
#include "virtio_device.h"
#include <string.h>

static bool hs_common_virtio_queue_config_available(const hs_common_virtio_queue_t *q)
{
    return q != NULL && q->dev != NULL && q->size_max > 0 && q->role != 0;
}

size_t hs_common_virtio_queue_get_size(void)
{
    return sizeof(hs_common_virtio_queue_t);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_size_locked(
        hs_common_virtio_queue_t *q, uint32_t size)
{
    if(!hs_common_virtio_queue_config_available(q) || q->flags.ready)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(size == 0 || size > q->size_max)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    q->size = size;
    q->flags.config_dirty = 1;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_queue_config_set_addr(
        hs_common_virtio_queue_t *q, uint64_t *field, uint32_t which, uint64_t addr)
{
    if(!hs_common_virtio_queue_config_available(q) || q->flags.ready)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    *field = addr;
    if(which == 1u)
    {
        q->flags.desc_set = 1;
    }
    else if(which == 2u)
    {
        q->flags.driver_set = 1;
    }
    else
    {
        q->flags.device_set = 1;
    }
    q->flags.config_dirty = 1;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_queue_set_desc_addr_locked(
        hs_common_virtio_queue_t *q, uint64_t addr)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_queue_config_set_addr(q, &q->desc_addr, 1u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_desc_low_locked(
        hs_common_virtio_queue_t *q, uint32_t v)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t addr = (q->desc_addr & 0xffffffff00000000ULL) | (uint64_t)v;
    return hs_common_virtio_queue_config_set_addr(q, &q->desc_addr, 1u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_desc_high_locked(
        hs_common_virtio_queue_t *q, uint32_t v)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t addr = (q->desc_addr & 0xffffffffULL) | (((uint64_t)v) << 32);
    return hs_common_virtio_queue_config_set_addr(q, &q->desc_addr, 1u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_driver_addr_locked(
        hs_common_virtio_queue_t *q, uint64_t addr)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_queue_config_set_addr(q, &q->driver_addr, 2u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_driver_low_locked(
        hs_common_virtio_queue_t *q, uint32_t v)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t addr = (q->driver_addr & 0xffffffff00000000ULL) | (uint64_t)v;
    return hs_common_virtio_queue_config_set_addr(q, &q->driver_addr, 2u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_driver_high_locked(
        hs_common_virtio_queue_t *q, uint32_t v)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t addr = (q->driver_addr & 0xffffffffULL) | (((uint64_t)v) << 32);
    return hs_common_virtio_queue_config_set_addr(q, &q->driver_addr, 2u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_device_addr_locked(
        hs_common_virtio_queue_t *q, uint64_t addr)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_queue_config_set_addr(q, &q->device_addr, 3u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_device_low_locked(
        hs_common_virtio_queue_t *q, uint32_t v)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t addr = (q->device_addr & 0xffffffff00000000ULL) | (uint64_t)v;
    return hs_common_virtio_queue_config_set_addr(q, &q->device_addr, 3u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_device_high_locked(
        hs_common_virtio_queue_t *q, uint32_t v)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t addr = (q->device_addr & 0xffffffffULL) | (((uint64_t)v) << 32);
    return hs_common_virtio_queue_config_set_addr(q, &q->device_addr, 3u, addr);
}

hs_common_virtio_error_t hs_common_virtio_queue_enable_locked(hs_common_virtio_queue_t *q)
{
    if(q == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_t *dev = q->dev;
    hs_common_virtio_device_queue_refresh_locked(dev, q->index);
    if(!hs_common_virtio_device_config_update_allowed_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(q->flags.resetting)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(!dev->flags.legacy && !dev->flags.features_ok)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(!hs_common_virtio_queue_config_available(q) || q->flags.broken)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(!q->flags.desc_set || !q->flags.driver_set || !q->flags.device_set)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    q->flags.legacy = dev->flags.legacy ? 1u : 0u;
    bool packed = (!dev->flags.legacy) &&
                  hs_common_virtio_device_feature_negotiated_locked(dev, HS_COMMON_VIRTIO_F_RING_PACKED);
    q->flags.packed = packed ? 1u : 0u;
    if(q->size == 0 || q->size > q->size_max)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(!packed && !hs_common_virtio_is_power_of_two(q->size))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if((q->desc_addr % 16u) != 0 ||
       (q->driver_addr % (packed ? 4u : 2u)) != 0 ||
       (q->device_addr % 4u) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(q->flags.config_dirty)
    {
        hs_common_virtio_queue_reset_state_locked(q);
        q->flags.config_dirty = 0;
    }
    hs_common_virtio_error_t err;
    if(packed)
    {
        err = hs_common_virtio_packed_enable_init_locked(q);
    }
    else
    {
        err = hs_common_virtio_split_enable_init_locked(q);
    }
    if(err != HS_COMMON_VIRTIO_OK)
    {
        q->flags.ready = 0;
        return err;
    }
    q->flags.ready = 1;
    q->flags.resetting = 0;
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_queue_disable_locked(hs_common_virtio_queue_t *q)
{
    if(q == NULL)
    {
        return;
    }
    q->flags.ready = 0;
    q->flags.notify_pending = 0;
    q->flags.notify_wrap_toggled = 0;
    q->notify_old = 0;
    q->notify_new = 0;
}

void hs_common_virtio_queue_reset_state_locked(hs_common_virtio_queue_t *q)
{
    if(q == NULL)
    {
        return;
    }
    q->last_avail_idx = 0;
    q->used_idx = 0;
    q->next_avail_off = 0;
    q->avail_wrap = 1;
    q->next_used_off = 0;
    q->used_wrap = 1;
    q->inuse = 0;
    q->seq_next = 0;
    q->seq_complete = 0;
    q->signalled_used = 0;
    q->notify_old = 0;
    q->notify_new = 0;
    q->flags.ready = 0;
    q->flags.resetting = 0;
    q->flags.broken = 0;
    q->flags.signalled_used_valid = 0;
    q->flags.notify_pending = 0;
    q->flags.notify_wrap_toggled = 0;
}

void hs_common_virtio_queue_reset_full_locked(hs_common_virtio_queue_t *q)
{
    if(q == NULL)
    {
        return;
    }
    hs_common_virtio_queue_reset_state_locked(q);
    q->size = 0;
    q->desc_addr = 0;
    q->driver_addr = 0;
    q->device_addr = 0;
    q->flags.desc_set = 0;
    q->flags.driver_set = 0;
    q->flags.device_set = 0;
    q->flags.config_dirty = 0;
    q->legacy_pfn = 0;
    q->legacy_align = 0;
}

hs_common_virtio_error_t hs_common_virtio_queue_reset_with_hook_locked(
        hs_common_virtio_device_t *dev, hs_common_virtio_queue_t *q)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    q->flags.resetting = 1;
    q->flags.ready = 0;
    hs_common_virtio_error_t err = HS_COMMON_VIRTIO_OK;
    if(dev != NULL && dev->ops != NULL && dev->ops->queue_reset != NULL)
    {
        err = dev->ops->queue_reset(dev, q->index);
    }
    hs_common_virtio_queue_reset_full_locked(q);
    if(err != HS_COMMON_VIRTIO_OK && dev != NULL)
    {
        hs_common_virtio_device_needs_reset_locked(dev);
    }
    q->flags.resetting = 0;
    return err;
}

hs_common_virtio_error_t hs_common_virtio_queue_legacy_activate_locked(
        hs_common_virtio_queue_t *q, uint32_t pfn, uint32_t guest_page_size)
{
    if(!hs_common_virtio_queue_config_available(q) || pfn == 0 || q->legacy_pfn != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(guest_page_size == 0 || !hs_common_virtio_is_power_of_two(guest_page_size))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t qsz = q->size;
    if(qsz == 0 || qsz > q->size_max || !hs_common_virtio_is_power_of_two(qsz))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint64_t align = q->legacy_align != 0 ? (uint64_t)q->legacy_align : (uint64_t)guest_page_size;
    if(align < 4u || !hs_common_virtio_is_power_of_two((uint32_t)align))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if((uint64_t)pfn > (UINT64_MAX / (uint64_t)guest_page_size))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint64_t desc_addr = (uint64_t)pfn * (uint64_t)guest_page_size;
    uint64_t desc_len = (uint64_t)16u * (uint64_t)qsz;
    if(!hs_common_virtio_range_valid(desc_addr, desc_len))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint64_t avail_addr = desc_addr + desc_len;
    uint64_t avail_tail_len = 6u + 2u * (uint64_t)qsz;
    if(!hs_common_virtio_range_valid(avail_addr, avail_tail_len))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint64_t avail_end = avail_addr + avail_tail_len;
    if(avail_end > (UINT64_MAX - (align - 1u)))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint64_t used_addr = hs_common_virtio_align_up_u64(avail_end, align);
    uint64_t used_len = hs_common_virtio_align_up_u64(6u + 8u * (uint64_t)qsz, align);
    if(used_addr < desc_addr)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint64_t total_size = (used_addr - desc_addr) + used_len;
    if(!hs_common_virtio_range_valid(desc_addr, total_size))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if((desc_addr % 16u) != 0 || (avail_addr % 2u) != 0 ||
       (used_addr % 4u) != 0 || (used_addr % align) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_queue_reset_state_locked(q);
    q->flags.legacy = 1;
    q->flags.packed = 0;
    q->desc_addr = desc_addr;
    q->driver_addr = avail_addr;
    q->device_addr = used_addr;
    q->flags.desc_set = 1;
    q->flags.driver_set = 1;
    q->flags.device_set = 1;
    q->flags.config_dirty = 0;
    q->legacy_pfn = pfn;
    q->flags.ready = 1;
    q->flags.resetting = 0;
    return HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_queue_is_ready_locked(const hs_common_virtio_queue_t *q)
{
    return q != NULL && q->flags.ready != 0;
}

bool hs_common_virtio_queue_is_resetting_locked(const hs_common_virtio_queue_t *q)
{
    return q != NULL && q->flags.resetting != 0;
}
