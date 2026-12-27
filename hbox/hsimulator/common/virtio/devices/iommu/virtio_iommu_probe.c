/***************************************************************
 * Name:      virtio_iommu_probe.c
 * Purpose:   实现virtio-iommu PROBE响应格式化与缓存
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_iommu_internal.h"
#include <string.h>

static void hs_common_probe_wr16(uint8_t *buf, uint16_t v)
{
    hs_common_virtio_encode_u16(buf, v, false);
}

static void hs_common_probe_wr64(uint8_t *buf, uint64_t v)
{
    hs_common_virtio_encode_u64(buf, v, false);
}

static hs_common_virtio_error_t hs_common_probe_complete_locked(hs_common_virtio_iommu_t *dev,
        uint32_t used_len, bool has_write)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL)
    {
        memset(slot, 0, sizeof(*slot));
        slot->dev = dev;
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = slot->chain.id;
    c.ndescs = slot->chain.ndescs;
    c.seq = slot->chain.seq;
    c.len = used_len;
    c.has_write = has_write ? 1u : 0u;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    memset(slot, 0, sizeof(*slot));
    slot->dev = dev;
    return err;
}

static hs_common_virtio_error_t hs_common_probe_write_zeros_locked(hs_common_virtio_iommu_t *dev,
        uint64_t offset, uint32_t len)
{
    static const uint8_t zeros[256] = { 0 };
    while(len > 0)
    {
        uint32_t chunk = len > sizeof(zeros) ? (uint32_t)sizeof(zeros) : len;
        if(hs_common_virtio_chain_write(&dev->request.chain, &dev->base.mem,
                offset, zeros, chunk, NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        offset += chunk;
        len -= chunk;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_probe_write_tail_locked(hs_common_virtio_iommu_t *dev,
        uint64_t offset, uint8_t status)
{
    uint8_t tail[4] = { 0, 0, 0, 0 };
    tail[0] = status;
    if(hs_common_virtio_chain_write(&dev->request.chain, &dev->base.mem, offset,
            tail, sizeof(tail), NULL) != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_iommu_probe_zero_tail_locked(
        hs_common_virtio_iommu_t *dev, uint32_t status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    if(slot->chain.writable_len < (uint64_t)dev->caps.probe_size + 4u)
    {
        return hs_common_probe_complete_locked(dev, 0, false);
    }
    hs_common_virtio_error_t err = hs_common_probe_write_zeros_locked(dev, 0,
            dev->caps.probe_size);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        memset(slot, 0, sizeof(*slot));
        slot->dev = dev;
        return err;
    }
    err = hs_common_probe_write_tail_locked(dev, dev->caps.probe_size, (uint8_t)status);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        memset(slot, 0, sizeof(*slot));
        slot->dev = dev;
        return err;
    }
    return hs_common_probe_complete_locked(dev, dev->caps.probe_size + 4u, true);
}

hs_common_virtio_error_t virtio_iommu_probe_finish_locked(
        hs_common_virtio_iommu_t *dev, uint32_t status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    if(status == VIRTIO_IOMMU_S_OK)
    {
        uint32_t count = slot->probe_prop_count;
        if(count > HS_COMMON_VIRTIO_IOMMU_MAX_PROPS_PER_ENDPOINT ||
           (uint64_t)count * 24u > dev->caps.probe_size)
        {
            return virtio_iommu_probe_zero_tail_locked(dev, VIRTIO_IOMMU_S_INVAL);
        }
        uint32_t msi_count = 0;
        bool bad = false;
        for(uint32_t i = 0; i < count; i++)
        {
            const hs_common_virtio_iommu_probe_prop_t *p = &slot->probe_props[i];
            if(p->subtype > VIRTIO_IOMMU_RESV_MEM_T_MSI ||
               p->start > p->end)
            {
                bad = true;
                break;
            }
            if(p->subtype == VIRTIO_IOMMU_RESV_MEM_T_MSI)
            {
                msi_count++;
                if(msi_count > 1u)
                {
                    bad = true;
                    break;
                }
            }
            for(uint32_t j = 0; j < i; j++)
            {
                const hs_common_virtio_iommu_probe_prop_t *q = &slot->probe_props[j];
                if(!(p->end < q->start || q->end < p->start))
                {
                    bad = true;
                    break;
                }
            }
            if(bad)
            {
                break;
            }
        }
        if(bad)
        {
            return virtio_iommu_probe_zero_tail_locked(dev, VIRTIO_IOMMU_S_DEVERR);
        }
        for(uint32_t i = 0; i < count; i++)
        {
            const hs_common_virtio_iommu_probe_prop_t *p = &slot->probe_props[i];
            uint8_t prop[24];
            memset(prop, 0, sizeof(prop));
            hs_common_probe_wr16(prop + 0, (uint16_t)VIRTIO_IOMMU_PROBE_T_RESV_MEM);
            hs_common_probe_wr16(prop + 2, 20u);
            prop[4] = p->subtype;
            hs_common_probe_wr64(prop + 8, p->start);
            hs_common_probe_wr64(prop + 16, p->end);
            if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem,
                    (uint64_t)i * 24u, prop, sizeof(prop), NULL) != HS_COMMON_VIRTIO_OK)
            {
                memset(slot, 0, sizeof(*slot));
                slot->dev = dev;
                return HS_COMMON_VIRTIO_ERR_IO;
            }
        }
        uint32_t used_bytes = count * 24u;
        if(used_bytes < dev->caps.probe_size)
        {
            hs_common_virtio_error_t err = hs_common_probe_write_zeros_locked(dev, used_bytes,
                    dev->caps.probe_size - used_bytes);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                memset(slot, 0, sizeof(*slot));
                slot->dev = dev;
                return err;
            }
        }
        hs_common_virtio_error_t err = hs_common_probe_write_tail_locked(dev,
                dev->caps.probe_size, VIRTIO_IOMMU_S_OK);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            memset(slot, 0, sizeof(*slot));
            slot->dev = dev;
            return err;
        }
        if(slot->endpoint_index_valid != 0 &&
           slot->endpoint_index < HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS)
        {
            hs_common_virtio_iommu_endpoint_t *ep = &dev->endpoints[slot->endpoint_index];
            if(ep->used == 0)
            {
                memset(ep, 0, sizeof(*ep));
                ep->used = 1;
                ep->endpoint_id = slot->endpoint;
                ep->domain_id = 0xffffffffu;
            }
            ep->prop_count = count;
            for(uint32_t i = 0; i < count; i++)
            {
                ep->props[i] = slot->probe_props[i];
                memset(ep->props[i].reserved, 0, sizeof(ep->props[i].reserved));
            }
        }
        return hs_common_probe_complete_locked(dev, dev->caps.probe_size + 4u, true);
    }
    return virtio_iommu_probe_zero_tail_locked(dev, status);
}
