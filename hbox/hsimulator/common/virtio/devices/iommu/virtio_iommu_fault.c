/***************************************************************
 * Name:      virtio_iommu_fault.c
 * Purpose:   实现virtio-iommu故障事件队列与事件队列发送
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_iommu_internal.h"
#include <string.h>

#define VIRTIO_IOMMU_FAULT_EINVAL 22
#define VIRTIO_IOMMU_FAULT_ENOSPC 28

static void hs_common_io_wr16(uint8_t *buf, uint16_t v)
{
    hs_common_virtio_encode_u16(buf, v, false);
}

static void hs_common_io_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static void hs_common_io_wr64(uint8_t *buf, uint64_t v)
{
    hs_common_virtio_encode_u64(buf, v, false);
}

static bool hs_common_io_chain_only_write(const hs_common_virtio_chain_t *chain)
{
    if(chain == NULL || chain->readable_len != 0 || !chain->has_write)
    {
        return false;
    }
    for(uint32_t i = 0; i < chain->seg_count; i++)
    {
        if(chain->segs[i].write == 0)
        {
            return false;
        }
    }
    return true;
}

bool virtio_iommu_eventq_valid_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 1u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return false;
    }
    hs_common_virtio_queue_cursor_t cursor;
    memset(&cursor, 0, sizeof(cursor));
    if(hs_common_virtio_queue_peek_begin_locked(q, &cursor) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_chain_t chain;
    memset(&chain, 0, sizeof(chain));
    hs_common_virtio_error_t err = hs_common_virtio_queue_peek_next_locked(q,
            &cursor, &chain);
    bool valid = false;
    if(err == HS_COMMON_VIRTIO_OK)
    {
        valid = hs_common_io_chain_only_write(&chain) && chain.writable_len >= 24u;
    }
    hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
    return valid;
}

void virtio_iommu_fault_clear_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(dev->faults, 0, sizeof(dev->faults));
    dev->fault_head = 0;
    dev->fault_count = 0;
}

int virtio_iommu_fault_push_internal_locked(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault)
{
    if(dev == NULL || fault == NULL)
    {
        return -VIRTIO_IOMMU_FAULT_EINVAL;
    }
    if(fault->reason > VIRTIO_IOMMU_FAULT_R_MAPPING)
    {
        return -VIRTIO_IOMMU_FAULT_EINVAL;
    }
    uint32_t allowed = VIRTIO_IOMMU_FAULT_F_READ | VIRTIO_IOMMU_FAULT_F_WRITE |
            VIRTIO_IOMMU_FAULT_F_ADDRESS;
    if((fault->flags & ~allowed) != 0)
    {
        return -VIRTIO_IOMMU_FAULT_EINVAL;
    }
    bool endpoint_ok = virtio_iommu_endpoint_find_locked(dev, fault->endpoint) != NULL;
    if(!endpoint_ok)
    {
        if(dev->backend != NULL && dev->backend->endpoint_exists != NULL)
        {
            int ret = dev->backend->endpoint_exists(dev,
                    fault->endpoint);
            endpoint_ok = ret > 0;
        }
        else
        {
            endpoint_ok = true;
        }
    }
    if(!endpoint_ok)
    {
        return -VIRTIO_IOMMU_FAULT_EINVAL;
    }
    if(dev->fault_count >= HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS)
    {
        return -VIRTIO_IOMMU_FAULT_ENOSPC;
    }
    hs_common_virtio_iommu_fault_rec_t f;
    memset(&f, 0, sizeof(f));
    f.reason = fault->reason;
    f.endpoint = fault->endpoint;
    f.flags = fault->flags & (VIRTIO_IOMMU_FAULT_F_READ | VIRTIO_IOMMU_FAULT_F_WRITE);
    if(fault->address != 0)
    {
        f.flags |= VIRTIO_IOMMU_FAULT_F_ADDRESS;
        f.address = fault->address;
    }
    uint32_t idx = (dev->fault_head + dev->fault_count) %
            HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS;
    dev->faults[idx] = f;
    dev->fault_count++;
    return 0;
}

int hs_common_virtio_iommu_fault_push_locked(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault)
{
    return virtio_iommu_fault_push_internal_locked(dev, fault);
}

int hs_common_virtio_iommu_fault_push(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault)
{
    if(dev == NULL)
    {
        return -VIRTIO_IOMMU_FAULT_EINVAL;
    }
    hs_common_virtio_device_lock(&dev->base);
    int r = hs_common_virtio_iommu_fault_push_locked(dev, fault);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return r;
}

static void hs_common_io_serialize_fault(const hs_common_virtio_iommu_fault_rec_t *f,
        uint8_t out[24])
{
    memset(out, 0, 24);
    out[0] = f->reason;
    hs_common_io_wr32(out + 4, f->flags);
    hs_common_io_wr32(out + 8, f->endpoint);
    hs_common_io_wr64(out + 16, (f->flags & VIRTIO_IOMMU_FAULT_F_ADDRESS) ? f->address : 0);
    (void)hs_common_io_wr16;
}

hs_common_virtio_error_t virtio_iommu_fault_send_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->fault_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 1u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(uint32_t limit = 0; limit < 16u; limit++)
    {
        if(dev->fault_count == 0)
        {
            break;
        }
        hs_common_virtio_queue_cursor_t cursor;
        memset(&cursor, 0, sizeof(cursor));
        hs_common_virtio_error_t err =
                hs_common_virtio_queue_peek_begin_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err == HS_COMMON_VIRTIO_ERR_STATE ? HS_COMMON_VIRTIO_OK : err;
        }
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        err = hs_common_virtio_queue_peek_next_locked(q, &cursor, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            return err == HS_COMMON_VIRTIO_ERR_STATE ? HS_COMMON_VIRTIO_OK : err;
        }
        if(!hs_common_io_chain_only_write(&chain) || chain.writable_len < 24u)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint8_t fbuf[24];
        hs_common_io_serialize_fault(&dev->faults[dev->fault_head], fbuf);
        if(hs_common_virtio_chain_write(&chain, &dev->base.mem, 0, fbuf,
                sizeof(fbuf), NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id;
        c.ndescs = chain.ndescs;
        c.seq = chain.seq;
        c.len = 24u;
        c.has_write = 1;
        bool notified = false;
        err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        dev->fault_head = (dev->fault_head + 1u) %
                HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS;
        dev->fault_count--;
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_io_fault_cb(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f)
{
    if(dev == NULL || f == NULL)
    {
        return;
    }
    (void)virtio_iommu_fault_push_internal_locked(dev, f);
}

void virtio_iommu_fault_poll_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL || dev->backend == NULL || dev->backend->poll_faults == NULL)
    {
        return;
    }
    if(!hs_common_virtio_device_can_process_locked(&dev->base) ||
       !hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    if(!virtio_iommu_eventq_valid_locked(dev))
    {
        return;
    }
    if(dev->fault_count >= HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS)
    {
        return;
    }
    uint32_t free_slots = HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS - dev->fault_count;
    uint32_t max = free_slots > 8u ? 8u : free_slots;
    (void)dev->backend->poll_faults(dev, hs_common_io_fault_cb, dev, max);
}
