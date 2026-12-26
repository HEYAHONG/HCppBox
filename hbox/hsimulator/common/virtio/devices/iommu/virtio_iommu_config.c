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

hs_common_virtio_error_t virtio_iommu_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    (void)base;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    for(uint32_t bit = 0; bit < 7u; bit++)
    {
        if(virtio_iommu_offered_locked(dev, bit))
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

hs_common_virtio_error_t virtio_iommu_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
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

void virtio_iommu_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)legacy;
    if(usr != NULL && base != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(base);
    }
}

uint32_t virtio_iommu_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return VIRTIO_IOMMU_CONFIG_SIZE;
}

bool virtio_iommu_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_IOMMU_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_IOMMU_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    hs_common_virtio_encode_u64(image + 0, dev->caps.page_size_mask, legacy_native);
    uint64_t in_start = 0, in_end = UINT64_MAX;
    if(virtio_iommu_offered_locked(dev, VIRTIO_IOMMU_F_INPUT_RANGE))
    {
        in_start = dev->caps.input_start;
        in_end = dev->caps.input_end;
    }
    hs_common_virtio_encode_u64(image + 8, in_start, legacy_native);
    hs_common_virtio_encode_u64(image + 16, in_end, legacy_native);
    uint32_t dom_start = 0, dom_end = 0xffffffffu;
    if(virtio_iommu_offered_locked(dev, VIRTIO_IOMMU_F_DOMAIN_RANGE))
    {
        dom_start = dev->caps.domain_start;
        dom_end = dev->caps.domain_end;
    }
    hs_common_virtio_encode_u32(image + 24, dom_start, legacy_native);
    hs_common_virtio_encode_u32(image + 28, dom_end, legacy_native);
    uint32_t probe_size = virtio_iommu_offered_locked(dev, VIRTIO_IOMMU_F_PROBE) ?
            dev->caps.probe_size : 0;
    hs_common_virtio_encode_u32(image + 32, probe_size, legacy_native);
    image[36] = virtio_iommu_offered_locked(dev, VIRTIO_IOMMU_F_BYPASS_CONFIG) ?
            (uint8_t)(dev->bypass & 1u) : 0;
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_iommu_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_IOMMU_CONFIG_SIZE)
    {
        return false;
    }
    if(offset == 36u && len == 1u &&
       virtio_iommu_offered_locked(dev, VIRTIO_IOMMU_F_BYPASS_CONFIG) &&
       virtio_iommu_neg_locked(dev, VIRTIO_IOMMU_F_BYPASS_CONFIG))
    {
        uint32_t value = buf[0] & 1u;
        if(value != (dev->bypass & 1u))
        {
            uint32_t old = dev->bypass;
            dev->bypass = value;
            if(hs_common_virtio_device_config_generation_bump_locked(&dev->base) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->bypass = old;
                return false;
            }
        }
    }
    return true;
}

uint32_t virtio_iommu_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_iommu_t *dev = (hs_common_virtio_iommu_t *)usr;
    (void)base;
    if(dev == NULL)
    {
        return 0;
    }
    if(index == 0u)
    {
        return dev->requestq_size;
    }
    if(index == 1u)
    {
        return dev->eventq_size;
    }
    return 0;
}

uint32_t virtio_iommu_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    (void)usr;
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
