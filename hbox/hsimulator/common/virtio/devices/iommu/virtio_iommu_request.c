/***************************************************************
 * Name:      virtio_iommu_request.c
 * Purpose:   实现virtio-iommu请求队列解析与分派
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_iommu_internal.h"
#include <string.h>

#define VIRTIO_IOMMU_LOOP_LIMIT 16u

static uint32_t hs_common_ir_rd32(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u32(buf + off, false);
}

static uint64_t hs_common_ir_rd64(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u64(buf + off, false);
}

static void hs_common_ir_slot_clear(hs_common_virtio_iommu_t *dev)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    memset(slot, 0, sizeof(*slot));
    slot->dev = dev;
}

static hs_common_virtio_error_t hs_common_ir_complete_locked(hs_common_virtio_iommu_t *dev,
        uint32_t used_len, bool has_write)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL)
    {
        hs_common_ir_slot_clear(dev);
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
    hs_common_ir_slot_clear(dev);
    return err;
}

static hs_common_virtio_error_t hs_common_ir_complete_zero_locked(hs_common_virtio_iommu_t *dev)
{
    return hs_common_ir_complete_locked(dev, 0, false);
}

hs_common_virtio_error_t virtio_iommu_tail_respond_locked(hs_common_virtio_iommu_t *dev,
        uint32_t status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    if(slot->type == VIRTIO_IOMMU_T_PROBE)
    {
        return virtio_iommu_probe_zero_tail_locked(dev, status);
    }
    if(slot->chain.writable_len < 4u)
    {
        return hs_common_ir_complete_zero_locked(dev);
    }
    uint8_t tail[4];
    memset(tail, 0, sizeof(tail));
    tail[0] = (uint8_t)status;
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, tail,
            sizeof(tail), NULL) != HS_COMMON_VIRTIO_OK)
    {
        hs_common_ir_slot_clear(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return hs_common_ir_complete_locked(dev, 4u, true);
}

static bool hs_common_ir_range_overlap(uint64_t a_start, uint64_t a_end,
        uint64_t b_start, uint64_t b_end)
{
    return !(a_end < b_start || b_end < a_start);
}

static uint32_t hs_common_ir_map_status(int status)
{
    if(status == 0)
    {
        return VIRTIO_IOMMU_S_OK;
    }
    if(status >= 0 && status <= (int)VIRTIO_IOMMU_S_NOMEM)
    {
        return (uint32_t)status;
    }
    return VIRTIO_IOMMU_S_DEVERR;
}

static hs_common_virtio_error_t hs_common_ir_handle_attach_locked(hs_common_virtio_iommu_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    uint32_t domain = hs_common_ir_rd32(buf, 4);
    uint32_t endpoint = hs_common_ir_rd32(buf, 8);
    uint32_t flags = hs_common_ir_rd32(buf, 12);
    if(buf[16] != 0 || buf[17] != 0 || buf[18] != 0 || buf[19] != 0)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    if((flags & ~VIRTIO_IOMMU_ATTACH_F_BYPASS) != 0)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    if((flags & VIRTIO_IOMMU_ATTACH_F_BYPASS) != 0 &&
       !virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_BYPASS_CONFIG))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    if(virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_DOMAIN_RANGE) &&
       (domain < dev->caps.domain_start || domain > dev->caps.domain_end))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
    }
    hs_common_virtio_iommu_endpoint_t *ep =
            virtio_iommu_endpoint_find_locked(dev, endpoint);
    int ep_idx = -1;
    if(ep != NULL)
    {
        ep_idx = (int)(ep - dev->endpoints);
    }
    else
    {
        if(dev->backend->endpoint_exists != NULL)
        {
            int ret = dev->backend->endpoint_exists(dev, endpoint);
            if(ret < 0)
            {
                return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_DEVERR);
            }
            if(ret == 0)
            {
                return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOENT);
            }
        }
        else
        {
            return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOENT);
        }
        ep_idx = virtio_iommu_endpoint_alloc_locked(dev);
        if(ep_idx < 0)
        {
            return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOMEM);
        }
    }
    hs_common_virtio_iommu_domain_t *dom =
            virtio_iommu_domain_find_locked(dev, domain);
    uint32_t new_domain = 0;
    int dom_idx = -1;
    if(dom != NULL)
    {
        dom_idx = (int)(dom - dev->domains);
        uint32_t bypass = (flags & VIRTIO_IOMMU_ATTACH_F_BYPASS) ? 1u : 0u;
        if((dom->bypass ? 1u : 0u) != bypass)
        {
            return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
        }
        new_domain = 0;
    }
    else
    {
        dom_idx = virtio_iommu_domain_alloc_locked(dev);
        if(dom_idx < 0)
        {
            return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOMEM);
        }
        new_domain = 1;
    }
    slot->type = VIRTIO_IOMMU_T_ATTACH;
    slot->domain = domain;
    slot->endpoint = endpoint;
    slot->flags = flags;
    slot->endpoint_index = (uint32_t)ep_idx;
    slot->endpoint_index_valid = 1;
    slot->domain_index = (uint32_t)dom_idx;
    slot->domain_index_valid = 1;
    slot->new_domain = new_domain;
    slot->token = virtio_iommu_next_token_locked(dev);
    slot->pending = 0;
    int st = dev->backend->attach != NULL ?
            dev->backend->attach(dev, slot->token, slot,
                    endpoint, domain, flags) : (int)VIRTIO_IOMMU_S_UNSUPP;
    if(st == HS_COMMON_VIRTIO_IOMMU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_iommu_request_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_ir_handle_detach_locked(hs_common_virtio_iommu_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    uint32_t domain = hs_common_ir_rd32(buf, 4);
    uint32_t endpoint = hs_common_ir_rd32(buf, 8);
    hs_common_virtio_iommu_endpoint_t *ep =
            virtio_iommu_endpoint_find_locked(dev, endpoint);
    if(ep == NULL)
    {
        if(dev->backend->endpoint_exists != NULL)
        {
            int ret = dev->backend->endpoint_exists(dev, endpoint);
            if(ret < 0)
            {
                return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_DEVERR);
            }
            if(ret > 0)
            {
                return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
            }
        }
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOENT);
    }
    if(ep->domain_id == 0xffffffffu || ep->domain_id != domain)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    hs_common_virtio_iommu_domain_t *dom =
            virtio_iommu_domain_find_locked(dev, domain);
    if(dom == NULL)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    slot->type = VIRTIO_IOMMU_T_DETACH;
    slot->domain = domain;
    slot->endpoint = endpoint;
    slot->endpoint_index = (uint32_t)(ep - dev->endpoints);
    slot->endpoint_index_valid = 1;
    slot->domain_index = (uint32_t)(dom - dev->domains);
    slot->domain_index_valid = 1;
    slot->token = virtio_iommu_next_token_locked(dev);
    slot->pending = 0;
    int st = dev->backend->detach != NULL ?
            dev->backend->detach(dev, slot->token, slot,
                    endpoint, domain) : (int)VIRTIO_IOMMU_S_UNSUPP;
    if(st == HS_COMMON_VIRTIO_IOMMU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_iommu_request_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_ir_handle_map_locked(hs_common_virtio_iommu_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    uint32_t domain = hs_common_ir_rd32(buf, 4);
    uint64_t virt_start = hs_common_ir_rd64(buf, 8);
    uint64_t virt_end = hs_common_ir_rd64(buf, 16);
    uint64_t phys_start = hs_common_ir_rd64(buf, 24);
    uint32_t flags = hs_common_ir_rd32(buf, 32);
    if(!virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_MAP_UNMAP))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_UNSUPP);
    }
    uint32_t allowed = VIRTIO_IOMMU_MAP_F_READ | VIRTIO_IOMMU_MAP_F_WRITE;
    if(virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_MMIO))
    {
        allowed |= VIRTIO_IOMMU_MAP_F_MMIO;
    }
    if((flags & ~allowed) != 0 ||
       ((flags & VIRTIO_IOMMU_MAP_F_MMIO) != 0 &&
        !virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_MMIO)))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    if(virt_end < virt_start)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    uint64_t mask = dev->caps.page_size_mask;
    uint64_t granule = mask & (~mask + 1ULL);
    if(granule == 0)
    {
        granule = 1u;
    }
    uint64_t gm1 = granule - 1ULL;
    if((virt_start & gm1) != 0 || (phys_start & gm1) != 0 ||
       (virt_end & gm1) != gm1)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
    }
    uint64_t delta = virt_end - virt_start;
    if(phys_start > UINT64_MAX - delta)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
    }
    uint64_t phys_end = phys_start + delta;
    if(dev->caps.phys_addr_limit != 0 && phys_end > dev->caps.phys_addr_limit)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
    }
    if(virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_INPUT_RANGE) &&
       (virt_start < dev->caps.input_start || virt_end > dev->caps.input_end))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
    }
    if(virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_DOMAIN_RANGE) &&
       (domain < dev->caps.domain_start || domain > dev->caps.domain_end))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
    }
    hs_common_virtio_iommu_domain_t *dom =
            virtio_iommu_domain_find_locked(dev, domain);
    if(dom == NULL)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOENT);
    }
    if(dom->bypass != 0)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS; i++)
    {
        hs_common_virtio_iommu_mapping_t *m = &dev->mappings[i];
        if(m->used != 0 && m->domain_id == domain &&
           hs_common_ir_range_overlap(m->virt_start, m->virt_end, virt_start, virt_end))
        {
            return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
        }
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS; i++)
    {
        hs_common_virtio_iommu_endpoint_t *ep = &dev->endpoints[i];
        if(ep->used == 0 || ep->domain_id != domain)
        {
            continue;
        }
        for(uint32_t k = 0; k < ep->prop_count &&
                k < HS_COMMON_VIRTIO_IOMMU_MAX_PROPS_PER_ENDPOINT; k++)
        {
            if(hs_common_ir_range_overlap(ep->props[k].start, ep->props[k].end,
                    virt_start, virt_end))
            {
                return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
            }
        }
    }
    int midx = virtio_iommu_mapping_alloc_locked(dev);
    if(midx < 0)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOMEM);
    }
    slot->type = VIRTIO_IOMMU_T_MAP;
    slot->domain = domain;
    slot->virt_start = virt_start;
    slot->virt_end = virt_end;
    slot->phys_start = phys_start;
    slot->flags = flags;
    slot->mapping_index = (uint32_t)midx;
    slot->mapping_index_valid = 1;
    slot->token = virtio_iommu_next_token_locked(dev);
    slot->pending = 0;
    int st = dev->backend->map != NULL ?
            dev->backend->map(dev, slot->token, slot,
                    domain, virt_start, virt_end, phys_start, flags) :
            (int)VIRTIO_IOMMU_S_UNSUPP;
    if(st == HS_COMMON_VIRTIO_IOMMU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_iommu_request_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_ir_handle_unmap_locked(hs_common_virtio_iommu_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    uint32_t domain = hs_common_ir_rd32(buf, 4);
    uint64_t virt_start = hs_common_ir_rd64(buf, 8);
    uint64_t virt_end = hs_common_ir_rd64(buf, 16);
    if(!virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_MAP_UNMAP))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_UNSUPP);
    }
    if(buf[24] != 0 || buf[25] != 0 || buf[26] != 0 || buf[27] != 0)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    if(virt_end < virt_start)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    if(virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_DOMAIN_RANGE) &&
       (domain < dev->caps.domain_start || domain > dev->caps.domain_end))
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
    }
    hs_common_virtio_iommu_domain_t *dom =
            virtio_iommu_domain_find_locked(dev, domain);
    if(dom == NULL)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_NOENT);
    }
    if(dom->bypass != 0)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_INVAL);
    }
    bool any = false;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS; i++)
    {
        hs_common_virtio_iommu_mapping_t *m = &dev->mappings[i];
        if(m->used == 0 || m->domain_id != domain)
        {
            continue;
        }
        if(hs_common_ir_range_overlap(m->virt_start, m->virt_end, virt_start, virt_end))
        {
            any = true;
            if(m->virt_start < virt_start || m->virt_end > virt_end)
            {
                return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_RANGE);
            }
        }
    }
    if(!any)
    {
        return virtio_iommu_tail_respond_locked(dev, VIRTIO_IOMMU_S_OK);
    }
    slot->type = VIRTIO_IOMMU_T_UNMAP;
    slot->domain = domain;
    slot->virt_start = virt_start;
    slot->virt_end = virt_end;
    slot->token = virtio_iommu_next_token_locked(dev);
    slot->pending = 0;
    int st = dev->backend->unmap != NULL ?
            dev->backend->unmap(dev, slot->token, slot,
                    domain, virt_start, virt_end) :
            (int)VIRTIO_IOMMU_S_UNSUPP;
    if(st == HS_COMMON_VIRTIO_IOMMU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_iommu_request_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_ir_handle_probe_locked(hs_common_virtio_iommu_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    uint32_t endpoint = hs_common_ir_rd32(buf, 4);
    hs_common_virtio_iommu_endpoint_t *ep =
            virtio_iommu_endpoint_find_locked(dev, endpoint);
    uint32_t ep_idx = 0;
    bool have_idx = false;
    if(ep != NULL)
    {
        ep_idx = (uint32_t)(ep - dev->endpoints);
        have_idx = true;
    }
    else
    {
        if(dev->backend->endpoint_exists == NULL)
        {
            return virtio_iommu_probe_zero_tail_locked(dev, VIRTIO_IOMMU_S_NOENT);
        }
        int ret = dev->backend->endpoint_exists(dev, endpoint);
        if(ret == 0)
        {
            return virtio_iommu_probe_zero_tail_locked(dev, VIRTIO_IOMMU_S_NOENT);
        }
        if(ret < 0)
        {
            return virtio_iommu_probe_zero_tail_locked(dev, VIRTIO_IOMMU_S_DEVERR);
        }
        int idx = virtio_iommu_endpoint_alloc_locked(dev);
        if(idx < 0)
        {
            return virtio_iommu_probe_zero_tail_locked(dev, VIRTIO_IOMMU_S_NOMEM);
        }
        ep_idx = (uint32_t)idx;
        have_idx = true;
    }
    slot->type = VIRTIO_IOMMU_T_PROBE;
    slot->endpoint = endpoint;
    slot->endpoint_index = ep_idx;
    slot->endpoint_index_valid = have_idx ? 1u : 0u;
    slot->probe_prop_count = 0;
    memset(slot->probe_props, 0, sizeof(slot->probe_props));
    slot->token = virtio_iommu_next_token_locked(dev);
    slot->pending = 0;
    int st = dev->backend->probe != NULL ?
            dev->backend->probe(dev, slot->token, slot, endpoint,
                    slot->probe_props, HS_COMMON_VIRTIO_IOMMU_MAX_PROPS_PER_ENDPOINT,
                    &slot->probe_prop_count) : (int)VIRTIO_IOMMU_S_UNSUPP;
    if(st == HS_COMMON_VIRTIO_IOMMU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_iommu_request_handle_completion_locked(dev, st);
}

hs_common_virtio_error_t virtio_iommu_request_handle_completion_locked(
        hs_common_virtio_iommu_t *dev, int status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    if(status == HS_COMMON_VIRTIO_IOMMU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    slot->pending = 0;
    slot->completion_ready = 0;
    uint32_t result = hs_common_ir_map_status(status);
    if(slot->type == VIRTIO_IOMMU_T_PROBE)
    {
        return virtio_iommu_probe_finish_locked(dev, result);
    }
    if(result == VIRTIO_IOMMU_S_OK)
    {
        switch(slot->type)
        {
        case VIRTIO_IOMMU_T_ATTACH:
            if(slot->endpoint_index_valid &&
               slot->endpoint_index < HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS)
            {
                hs_common_virtio_iommu_endpoint_t *ep =
                        &dev->endpoints[slot->endpoint_index];
                bool was_used = ep->used != 0;
                uint32_t old_dom = was_used ? ep->domain_id : 0xffffffffu;
                if(was_used && old_dom != 0xffffffffu && old_dom != slot->domain)
                {
                    hs_common_virtio_iommu_domain_t *od =
                            virtio_iommu_domain_find_locked(dev, old_dom);
                    if(od != NULL)
                    {
                        if(od->endpoint_count > 0)
                        {
                            od->endpoint_count--;
                        }
                        if(od->endpoint_count == 0)
                        {
                            virtio_iommu_domain_destroy_locked(dev, old_dom);
                        }
                    }
                    old_dom = 0xffffffffu;
                }
                if(!was_used)
                {
                    memset(ep, 0, sizeof(*ep));
                    ep->used = 1;
                    ep->endpoint_id = slot->endpoint;
                    ep->domain_id = 0xffffffffu;
                }
                else
                {
                    ep->endpoint_id = slot->endpoint;
                }
                if(slot->new_domain != 0 && slot->domain_index_valid &&
                   slot->domain_index < HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS)
                {
                    hs_common_virtio_iommu_domain_t *nd =
                            &dev->domains[slot->domain_index];
                    memset(nd, 0, sizeof(*nd));
                    nd->used = 1;
                    nd->domain_id = slot->domain;
                    nd->bypass = (slot->flags & VIRTIO_IOMMU_ATTACH_F_BYPASS) ? 1u : 0u;
                    nd->endpoint_count = 0;
                }
                hs_common_virtio_iommu_domain_t *nd =
                        virtio_iommu_domain_find_locked(dev, slot->domain);
                if(nd != NULL && old_dom != slot->domain)
                {
                    ep->domain_id = slot->domain;
                    nd->endpoint_count++;
                }
            }
            break;
        case VIRTIO_IOMMU_T_DETACH:
            if(slot->endpoint_index_valid &&
               slot->endpoint_index < HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS)
            {
                hs_common_virtio_iommu_endpoint_t *ep =
                        &dev->endpoints[slot->endpoint_index];
                if(ep->used != 0 && ep->domain_id == slot->domain)
                {
                    ep->domain_id = 0xffffffffu;
                }
            }
            if(slot->domain_index_valid &&
               slot->domain_index < HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS)
            {
                hs_common_virtio_iommu_domain_t *dom =
                        &dev->domains[slot->domain_index];
                if(dom->used != 0 && dom->domain_id == slot->domain)
                {
                    if(dom->endpoint_count > 0)
                    {
                        dom->endpoint_count--;
                    }
                    if(dom->endpoint_count == 0)
                    {
                        virtio_iommu_domain_destroy_locked(dev, slot->domain);
                    }
                }
            }
            break;
        case VIRTIO_IOMMU_T_MAP:
            if(slot->mapping_index_valid &&
               slot->mapping_index < HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS)
            {
                hs_common_virtio_iommu_mapping_t *m =
                        &dev->mappings[slot->mapping_index];
                memset(m, 0, sizeof(*m));
                m->used = 1;
                m->domain_id = slot->domain;
                m->virt_start = slot->virt_start;
                m->virt_end = slot->virt_end;
                m->phys_start = slot->phys_start;
                m->flags = slot->flags;
            }
            break;
        case VIRTIO_IOMMU_T_UNMAP:
            for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS; i++)
            {
                hs_common_virtio_iommu_mapping_t *m = &dev->mappings[i];
                if(m->used != 0 && m->domain_id == slot->domain &&
                   hs_common_ir_range_overlap(m->virt_start, m->virt_end,
                           slot->virt_start, slot->virt_end))
                {
                    memset(m, 0, sizeof(*m));
                }
            }
            break;
        default:
            break;
        }
    }
    return virtio_iommu_tail_respond_locked(dev, result);
}

void virtio_iommu_request_cancel_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->request.active && dev->request.token != 0 &&
       dev->backend != NULL && dev->backend->cancel != NULL)
    {
        dev->backend->cancel(dev, dev->request.token, &dev->request);
    }
    dev->request.token = 0;
    hs_common_ir_slot_clear(dev);
}

hs_common_virtio_error_t virtio_iommu_process_requestq_locked(
        hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_iommu_request_slot_t *slot = &dev->request;
    for(uint32_t limit = 0; limit < VIRTIO_IOMMU_LOOP_LIMIT; limit++)
    {
        if(slot->active)
        {
            break;
        }
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_ir_slot_clear(dev);
        slot->active = 1;
        slot->chain = chain;
        if(chain.readable_len < 4u)
        {
            err = hs_common_ir_complete_zero_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t buf[72];
        memset(buf, 0, sizeof(buf));
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, buf, 4,
                NULL) != HS_COMMON_VIRTIO_OK)
        {
            hs_common_ir_slot_clear(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t type = buf[0];
        slot->type = type;
        uint32_t minlen = 0;
        switch(type)
        {
        case VIRTIO_IOMMU_T_ATTACH:
        case VIRTIO_IOMMU_T_DETACH:
            minlen = 20u;
            break;
        case VIRTIO_IOMMU_T_MAP:
            minlen = 36u;
            break;
        case VIRTIO_IOMMU_T_UNMAP:
            minlen = 28u;
            break;
        case VIRTIO_IOMMU_T_PROBE:
            minlen = 72u;
            break;
        default:
            minlen = 0;
            break;
        }
        if(minlen == 0 || chain.readable_len < minlen)
        {
            err = hs_common_ir_complete_zero_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(type == VIRTIO_IOMMU_T_PROBE)
        {
            if(!virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_PROBE))
            {
                err = hs_common_ir_complete_zero_locked(dev);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                continue;
            }
            if(chain.writable_len < (uint64_t)dev->caps.probe_size + 4u)
            {
                err = hs_common_ir_complete_zero_locked(dev);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                continue;
            }
        }
        else if(chain.writable_len < 4u)
        {
            err = hs_common_ir_complete_zero_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, buf,
                minlen, NULL) != HS_COMMON_VIRTIO_OK)
        {
            hs_common_ir_slot_clear(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        switch(type)
        {
        case VIRTIO_IOMMU_T_ATTACH:
            err = hs_common_ir_handle_attach_locked(dev, buf);
            break;
        case VIRTIO_IOMMU_T_DETACH:
            err = hs_common_ir_handle_detach_locked(dev, buf);
            break;
        case VIRTIO_IOMMU_T_MAP:
            err = hs_common_ir_handle_map_locked(dev, buf);
            break;
        case VIRTIO_IOMMU_T_UNMAP:
            err = hs_common_ir_handle_unmap_locked(dev, buf);
            break;
        case VIRTIO_IOMMU_T_PROBE:
            err = hs_common_ir_handle_probe_locked(dev, buf);
            break;
        default:
            err = hs_common_ir_complete_zero_locked(dev);
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(slot->active)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
