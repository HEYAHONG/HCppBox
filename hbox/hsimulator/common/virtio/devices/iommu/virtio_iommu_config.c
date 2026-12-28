/***************************************************************
 * Name:      virtio_iommu_config.c
 * Purpose:   实现virtio-iommu配置空间、特性与bypass状态
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_iommu_internal.h"
#include <string.h>

#define VIRTIO_IOMMU_CONFIG_SIZE 40u

bool virtio_iommu_neg_locked(const hs_common_virtio_iommu_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

bool virtio_iommu_offered_locked(const hs_common_virtio_iommu_t *dev, uint32_t bit)
{
    if(dev == NULL || dev->backend == NULL)
    {
        return false;
    }
    const hs_common_virtio_iommu_caps_t *c = &dev->caps;
    switch(bit)
    {
    case VIRTIO_IOMMU_F_INPUT_RANGE:
        return c->input_range_valid != 0 && c->input_start <= c->input_end;
    case VIRTIO_IOMMU_F_DOMAIN_RANGE:
        return c->domain_range_valid != 0 && c->domain_start <= c->domain_end;
    case VIRTIO_IOMMU_F_MAP_UNMAP:
        return c->map_unmap != 0 &&
               dev->backend->map != NULL && dev->backend->unmap != NULL;
    case VIRTIO_IOMMU_F_BYPASS:
        return c->bypass != 0 && c->bypass_config == 0;
    case VIRTIO_IOMMU_F_PROBE:
        return c->probe != 0 && dev->backend->probe != NULL &&
               c->probe_size > 0 &&
               c->probe_size <= HS_COMMON_VIRTIO_IOMMU_MAX_PROBE_SIZE &&
               (c->probe_size % 4u) == 0;
    case VIRTIO_IOMMU_F_MMIO:
        return c->mmio != 0;
    case VIRTIO_IOMMU_F_BYPASS_CONFIG:
        return c->bypass_config != 0;
    default:
        return false;
    }
}

hs_common_virtio_error_t virtio_iommu_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    hs_common_virtio_iommu_t *d = (hs_common_virtio_iommu_t *)dev;
    if(d == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    for(uint32_t bit = 0; bit < 7u; bit++)
    {
        if(virtio_iommu_offered_locked(d, bit))
        {
            hs_common_virtio_feature_set(out, bit);
        }
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_iommu_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    if(guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(hs_common_virtio_feature_test(guest, VIRTIO_IOMMU_F_BYPASS) &&
       hs_common_virtio_feature_test(guest, VIRTIO_IOMMU_F_BYPASS_CONFIG))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_iommu_features_commit_cb(hs_common_virtio_device_t *dev, 
        bool legacy)
{
    (void)legacy;
    if(dev != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(dev);
    }
}

uint32_t virtio_iommu_config_size_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return VIRTIO_IOMMU_CONFIG_SIZE;
}

bool virtio_iommu_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_iommu_t *d = (hs_common_virtio_iommu_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_IOMMU_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_IOMMU_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    hs_common_virtio_encode_u64(image + 0, d->caps.page_size_mask, legacy_native);
    uint64_t in_start = 0, in_end = UINT64_MAX;
    if(virtio_iommu_offered_locked(d, VIRTIO_IOMMU_F_INPUT_RANGE))
    {
        in_start = d->caps.input_start;
        in_end = d->caps.input_end;
    }
    hs_common_virtio_encode_u64(image + 8, in_start, legacy_native);
    hs_common_virtio_encode_u64(image + 16, in_end, legacy_native);
    uint32_t dom_start = 0, dom_end = 0xffffffffu;
    if(virtio_iommu_offered_locked(d, VIRTIO_IOMMU_F_DOMAIN_RANGE))
    {
        dom_start = d->caps.domain_start;
        dom_end = d->caps.domain_end;
    }
    hs_common_virtio_encode_u32(image + 24, dom_start, legacy_native);
    hs_common_virtio_encode_u32(image + 28, dom_end, legacy_native);
    uint32_t probe_size = virtio_iommu_offered_locked(d, VIRTIO_IOMMU_F_PROBE) ?
            d->caps.probe_size : 0;
    hs_common_virtio_encode_u32(image + 32, probe_size, legacy_native);
    image[36] = virtio_iommu_offered_locked(d, VIRTIO_IOMMU_F_BYPASS_CONFIG) ?
            (uint8_t)(d->bypass & 1u) : 0;
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_iommu_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_iommu_t *d = (hs_common_virtio_iommu_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_IOMMU_CONFIG_SIZE)
    {
        return false;
    }
    if(offset == 36u && len == 1u &&
       virtio_iommu_offered_locked(d, VIRTIO_IOMMU_F_BYPASS_CONFIG) &&
       virtio_iommu_neg_locked(d, VIRTIO_IOMMU_F_BYPASS_CONFIG))
    {
        uint32_t value = buf[0] & 1u;
        if(value != (d->bypass & 1u))
        {
            uint32_t old = d->bypass;
            d->bypass = value;
            if(hs_common_virtio_device_config_generation_bump_locked(&d->base) !=
               HS_COMMON_VIRTIO_OK)
            {
                d->bypass = old;
                return false;
            }
        }
    }
    return true;
}

uint32_t virtio_iommu_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_iommu_t *d = (hs_common_virtio_iommu_t *)dev;
    if(d == NULL)
    {
        return 0;
    }
    if(index == 0u)
    {
        return d->requestq_size;
    }
    if(index == 1u)
    {
        return d->eventq_size;
    }
    return 0;
}

uint32_t virtio_iommu_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    if(index == 0u)
    {
        return HS_COMMON_VIRTIO_IOMMU_ROLE_REQUEST;
    }
    if(index == 1u)
    {
        return HS_COMMON_VIRTIO_IOMMU_ROLE_EVENT;
    }
    return 0;
}

void virtio_iommu_apply_pending_bypass_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL || dev->pending_initial_bypass_valid == 0)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    uint32_t desired = dev->pending_initial_bypass ? 1u : 0u;
    if(desired == (dev->bypass & 1u))
    {
        dev->pending_initial_bypass_valid = 0;
        return;
    }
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
    }
}


void hs_common_virtio_iommu_runtime_init(hs_common_virtio_iommu_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_iommu_runtime_set_io(hs_common_virtio_iommu_runtime_t *runtime,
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

void hs_common_virtio_iommu_runtime_get_io(const hs_common_virtio_iommu_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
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

void hs_common_virtio_iommu_runtime_set_transport_version(
        hs_common_virtio_iommu_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_iommu_runtime_get_transport_version(
        const hs_common_virtio_iommu_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_iommu_backend_init(hs_common_virtio_iommu_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_iommu_backend_set_usr(hs_common_virtio_iommu_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_iommu_backend_get_usr(
        const hs_common_virtio_iommu_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_iommu_virtio_iommu_req_head_init(struct virtio_iommu_req_head *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_req_tail_init(struct virtio_iommu_req_tail *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_req_attach_init(struct virtio_iommu_req_attach *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_req_detach_init(struct virtio_iommu_req_detach *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_req_map_init(struct virtio_iommu_req_map *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_req_unmap_init(struct virtio_iommu_req_unmap *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_req_probe_init(struct virtio_iommu_req_probe *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_probe_property_init(struct virtio_iommu_probe_property *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_probe_resv_mem_init(struct virtio_iommu_probe_resv_mem *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_iommu_virtio_iommu_fault_init(struct virtio_iommu_fault *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}


void hs_common_virtio_iommu_caps_init(hs_common_virtio_iommu_caps_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_iommu_probe_prop_init(hs_common_virtio_iommu_probe_prop_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_iommu_fault_rec_init(hs_common_virtio_iommu_fault_rec_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_iommu_caps_set_features(hs_common_virtio_iommu_caps_t *obj, bool input_range_valid, bool domain_range_valid, bool map_unmap, bool bypass, bool probe, bool mmio, bool bypass_config)
{
    if(obj == NULL) { return; }
    obj->reserved = 0u;
    obj->input_range_valid = input_range_valid ? 1u : 0u;
    obj->domain_range_valid = domain_range_valid ? 1u : 0u;
    obj->map_unmap = map_unmap ? 1u : 0u;
    obj->bypass = bypass ? 1u : 0u;
    obj->probe = probe ? 1u : 0u;
    obj->mmio = mmio ? 1u : 0u;
    obj->bypass_config = bypass_config ? 1u : 0u;
}
void hs_common_virtio_iommu_caps_get_features(const hs_common_virtio_iommu_caps_t *obj, bool * input_range_valid, bool * domain_range_valid, bool * map_unmap, bool * bypass, bool * probe, bool * mmio, bool * bypass_config)
{
    if(input_range_valid != NULL) { *input_range_valid = obj != NULL && obj->input_range_valid != 0; }
    if(domain_range_valid != NULL) { *domain_range_valid = obj != NULL && obj->domain_range_valid != 0; }
    if(map_unmap != NULL) { *map_unmap = obj != NULL && obj->map_unmap != 0; }
    if(bypass != NULL) { *bypass = obj != NULL && obj->bypass != 0; }
    if(probe != NULL) { *probe = obj != NULL && obj->probe != 0; }
    if(mmio != NULL) { *mmio = obj != NULL && obj->mmio != 0; }
    if(bypass_config != NULL) { *bypass_config = obj != NULL && obj->bypass_config != 0; }
}

void hs_common_virtio_iommu_caps_set_input_range(hs_common_virtio_iommu_caps_t *obj, uint64_t page_size_mask, uint64_t input_start, uint64_t input_end)
{
    if(obj == NULL) { return; }
    obj->page_size_mask = page_size_mask;
    obj->input_start = input_start;
    obj->input_end = input_end;
}
void hs_common_virtio_iommu_caps_get_input_range(const hs_common_virtio_iommu_caps_t *obj, uint64_t * page_size_mask, uint64_t * input_start, uint64_t * input_end)
{
    if(page_size_mask != NULL) { *page_size_mask = obj != NULL ? obj->page_size_mask : 0; }
    if(input_start != NULL) { *input_start = obj != NULL ? obj->input_start : 0; }
    if(input_end != NULL) { *input_end = obj != NULL ? obj->input_end : 0; }
}

void hs_common_virtio_iommu_caps_set_domain_range(hs_common_virtio_iommu_caps_t *obj, uint32_t domain_start, uint32_t domain_end)
{
    if(obj == NULL) { return; }
    obj->domain_start = domain_start;
    obj->domain_end = domain_end;
}
void hs_common_virtio_iommu_caps_get_domain_range(const hs_common_virtio_iommu_caps_t *obj, uint32_t * domain_start, uint32_t * domain_end)
{
    if(domain_start != NULL) { *domain_start = obj != NULL ? obj->domain_start : 0; }
    if(domain_end != NULL) { *domain_end = obj != NULL ? obj->domain_end : 0; }
}

void hs_common_virtio_iommu_caps_set_probe(hs_common_virtio_iommu_caps_t *obj, uint32_t probe_size, uint8_t initial_bypass, uint64_t phys_addr_limit)
{
    if(obj == NULL) { return; }
    obj->probe_size = probe_size;
    obj->initial_bypass = initial_bypass;
    obj->phys_addr_limit = phys_addr_limit;
}
void hs_common_virtio_iommu_caps_get_probe(const hs_common_virtio_iommu_caps_t *obj, uint32_t * probe_size, uint8_t * initial_bypass, uint64_t * phys_addr_limit)
{
    if(probe_size != NULL) { *probe_size = obj != NULL ? obj->probe_size : 0; }
    if(initial_bypass != NULL) { *initial_bypass = obj != NULL ? obj->initial_bypass : 0; }
    if(phys_addr_limit != NULL) { *phys_addr_limit = obj != NULL ? obj->phys_addr_limit : 0; }
}

void hs_common_virtio_iommu_probe_prop_set_all(hs_common_virtio_iommu_probe_prop_t *obj, uint8_t subtype, uint64_t start, uint64_t end)
{
    if(obj == NULL) { return; }
    obj->subtype = subtype;
    obj->start = start;
    obj->end = end;
}
void hs_common_virtio_iommu_probe_prop_get_all(const hs_common_virtio_iommu_probe_prop_t *obj, uint8_t * subtype, uint64_t * start, uint64_t * end)
{
    if(subtype != NULL) { *subtype = obj != NULL ? obj->subtype : 0; }
    if(start != NULL) { *start = obj != NULL ? obj->start : 0; }
    if(end != NULL) { *end = obj != NULL ? obj->end : 0; }
}

void hs_common_virtio_iommu_fault_rec_set_all(hs_common_virtio_iommu_fault_rec_t *obj, uint8_t reason, uint32_t flags, uint32_t endpoint, uint64_t address)
{
    if(obj == NULL) { return; }
    obj->reason = reason;
    obj->flags = flags;
    obj->endpoint = endpoint;
    obj->address = address;
}
void hs_common_virtio_iommu_fault_rec_get_all(const hs_common_virtio_iommu_fault_rec_t *obj, uint8_t * reason, uint32_t * flags, uint32_t * endpoint, uint64_t * address)
{
    if(reason != NULL) { *reason = obj != NULL ? obj->reason : 0; }
    if(flags != NULL) { *flags = obj != NULL ? obj->flags : 0; }
    if(endpoint != NULL) { *endpoint = obj != NULL ? obj->endpoint : 0; }
    if(address != NULL) { *address = obj != NULL ? obj->address : 0; }
}

void hs_common_virtio_iommu_backend_set_caps_probe(
        hs_common_virtio_iommu_backend_t *backend,
        uint32_t requestq_size, uint32_t eventq_size,
        const hs_common_virtio_iommu_caps_t *caps,
        int (*get_caps)(hs_common_virtio_iommu_t *dev, hs_common_virtio_iommu_caps_t *caps),
        int (*endpoint_exists)(hs_common_virtio_iommu_t *dev, uint32_t endpoint),
        int (*probe)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
                uint32_t endpoint, hs_common_virtio_iommu_probe_prop_t *props,
                uint32_t max_props, uint32_t *count))
{
    if(backend == NULL) { return; }
    backend->requestq_size = requestq_size;
    backend->eventq_size = eventq_size;
    if(caps != NULL) { backend->caps = *caps; } else { hs_common_virtio_iommu_caps_init(&backend->caps); }
    backend->get_caps = get_caps;
    backend->endpoint_exists = endpoint_exists;
    backend->probe = probe;
}
void hs_common_virtio_iommu_backend_get_caps_probe(
        const hs_common_virtio_iommu_backend_t *backend,
        uint32_t *requestq_size, uint32_t *eventq_size,
        hs_common_virtio_iommu_caps_t *caps,
        int (**get_caps)(hs_common_virtio_iommu_t *dev, hs_common_virtio_iommu_caps_t *caps),
        int (**endpoint_exists)(hs_common_virtio_iommu_t *dev, uint32_t endpoint),
        int (**probe)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
                uint32_t endpoint, hs_common_virtio_iommu_probe_prop_t *props,
                uint32_t max_props, uint32_t *count))
{
    if(requestq_size != NULL) { *requestq_size = backend != NULL ? backend->requestq_size : 0u; }
    if(eventq_size != NULL) { *eventq_size = backend != NULL ? backend->eventq_size : 0u; }
    if(caps != NULL) {
        if(backend != NULL) { *caps = backend->caps; } else { hs_common_virtio_iommu_caps_init(caps); }
    }
    if(get_caps != NULL) { *get_caps = backend != NULL ? backend->get_caps : NULL; }
    if(endpoint_exists != NULL) { *endpoint_exists = backend != NULL ? backend->endpoint_exists : NULL; }
    if(probe != NULL) { *probe = backend != NULL ? backend->probe : NULL; }
}
void hs_common_virtio_iommu_backend_set_attach_detach_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*attach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain, uint32_t flags),
        int (*detach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain))
{
    if(backend == NULL) { return; }
    backend->attach = attach;
    backend->detach = detach;
}
void hs_common_virtio_iommu_backend_get_attach_detach_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**attach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain, uint32_t flags),
        int (**detach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain))
{
    if(attach != NULL) { *attach = backend != NULL ? backend->attach : NULL; }
    if(detach != NULL) { *detach = backend != NULL ? backend->detach : NULL; }
}
void hs_common_virtio_iommu_backend_set_map_unmap_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*map)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end, uint64_t phys_start, uint32_t flags),
        int (*unmap)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end))
{
    if(backend == NULL) { return; }
    backend->map = map;
    backend->unmap = unmap;
}
void hs_common_virtio_iommu_backend_get_map_unmap_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**map)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end, uint64_t phys_start, uint32_t flags),
        int (**unmap)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end))
{
    if(map != NULL) { *map = backend != NULL ? backend->map : NULL; }
    if(unmap != NULL) { *unmap = backend != NULL ? backend->unmap : NULL; }
}
void hs_common_virtio_iommu_backend_set_poll_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_iommu_t *poll_ctx, uint32_t max),
        int (*poll_faults)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f), hs_common_virtio_iommu_t *poll_ctx, uint32_t max))
{
    if(backend == NULL) { return; }
    backend->poll_completions = poll_completions;
    backend->poll_faults = poll_faults;
}
void hs_common_virtio_iommu_backend_get_poll_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_iommu_t *poll_ctx, uint32_t max),
        int (**poll_faults)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f), hs_common_virtio_iommu_t *poll_ctx, uint32_t max))
{
    if(poll_completions != NULL) { *poll_completions = backend != NULL ? backend->poll_completions : NULL; }
    if(poll_faults != NULL) { *poll_faults = backend != NULL ? backend->poll_faults : NULL; }
}
void hs_common_virtio_iommu_backend_set_lifecycle_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        void (*cancel)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_iommu_t *dev))
{
    if(backend == NULL) { return; }
    backend->cancel = cancel;
    backend->reset = reset;
}
void hs_common_virtio_iommu_backend_get_lifecycle_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        void (**cancel)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_iommu_t *dev))
{
    if(cancel != NULL) { *cancel = backend != NULL ? backend->cancel : NULL; }
    if(reset != NULL) { *reset = backend != NULL ? backend->reset : NULL; }
}
