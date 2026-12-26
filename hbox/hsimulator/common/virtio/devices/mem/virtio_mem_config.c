/***************************************************************
 * Name:      virtio_mem_config.c
 * Purpose:   实现virtio-mem配置与特性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mem_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_mem_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    (void)base;
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)usr;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    if(dev->config.node_id_valid != 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_MEM_F_ACPI_PXM);
    }
    if(dev->config.unplugged_inaccessible != 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE);
    }
    if(dev->config.supports_persistent_suspend != 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_MEM_F_PERSISTENT_SUSPEND);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_mem_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)base;
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)usr;
    if(dev == NULL || guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->config.unplugged_inaccessible != 0 &&
       dev->config.require_unplugged_inaccessible != 0 &&
       !hs_common_virtio_feature_test(guest,
               HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_mem_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)legacy;
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)usr;
    if(dev == NULL || base == NULL)
    {
        return;
    }
    bool required = dev->config.unplugged_inaccessible != 0 &&
                    dev->config.require_unplugged_inaccessible != 0;
    bool accepted = hs_common_virtio_device_feature_negotiated_locked(base,
            HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE);
    dev->flags.backend_operational = (required && !accepted) ? 0u : 1u;
    hs_common_virtio_device_queues_refresh_locked(base);
}

uint32_t virtio_mem_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return 56u;
}

bool virtio_mem_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)usr;
    if(dev == NULL || buf == NULL || offset > 56u || len > 56u - offset)
    {
        return false;
    }
    uint8_t snap[56];
    memset(snap, 0, sizeof(snap));
    uint16_t node_id = 0;
    if(hs_common_virtio_feature_test(&dev->base.host_features,
            HS_COMMON_VIRTIO_MEM_F_ACPI_PXM))
    {
        node_id = dev->node_id;
    }
    hs_common_virtio_encode_u64(snap, dev->block_size, legacy_native);
    hs_common_virtio_encode_u16(snap + 8, node_id, legacy_native);
    hs_common_virtio_encode_u64(snap + 16, dev->addr, legacy_native);
    hs_common_virtio_encode_u64(snap + 24, dev->region_size, legacy_native);
    hs_common_virtio_encode_u64(snap + 32, dev->usable_region_size, legacy_native);
    hs_common_virtio_encode_u64(snap + 40, dev->plugged_size, legacy_native);
    hs_common_virtio_encode_u64(snap + 48, dev->requested_size, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

bool virtio_mem_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)usr;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}
