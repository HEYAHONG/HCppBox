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

hs_common_virtio_error_t virtio_mem_get_features_cb(hs_common_virtio_device_t *base,
        hs_common_virtio_features_t *out)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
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

hs_common_virtio_error_t virtio_mem_validate_features_cb(hs_common_virtio_device_t *base,
        const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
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

void virtio_mem_features_commit_cb(hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)legacy;
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
    if(dev == NULL)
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

uint32_t virtio_mem_config_size_cb(hs_common_virtio_device_t *base)
{
    (void)base;
    return 56u;
}

bool virtio_mem_config_read_cb(hs_common_virtio_device_t *base, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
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

bool virtio_mem_config_write_cb(hs_common_virtio_device_t *base, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)base;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}

void hs_common_virtio_mem_backend_config_init(hs_common_virtio_mem_backend_config_t *config)
{
    if(config == NULL)
    {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->block_size = 0x1000u;
    config->node_id = 5u;
    config->node_id_valid = 1u;
    config->addr = 0x100000u;
    config->region_size = 0x4000u;
    config->usable_region_size = 0x2000u;
    config->requested_size = 0x2000u;
    config->unplugged_inaccessible = 1u;
    config->require_unplugged_inaccessible = 0u;
    config->supports_persistent_suspend = 1u;
}

void hs_common_virtio_mem_backend_config_set_block(
        hs_common_virtio_mem_backend_config_t *config,
        uint64_t block_size, uint16_t node_id, uint8_t node_id_valid)
{
    if(config == NULL) return;
    config->block_size = block_size;
    config->node_id = node_id;
    config->node_id_valid = node_id_valid;
}

void hs_common_virtio_mem_backend_config_get_block(
        const hs_common_virtio_mem_backend_config_t *config,
        uint64_t *block_size, uint16_t *node_id, uint8_t *node_id_valid)
{
    if(block_size != NULL)
    {
        *block_size = config != NULL ? config->block_size : 0u;
    }
    if(node_id != NULL) *node_id = config != NULL ? config->node_id : 0u;
    if(node_id_valid != NULL)
    {
        *node_id_valid = config != NULL ? config->node_id_valid : 0u;
    }
}

void hs_common_virtio_mem_backend_config_set_region(
        hs_common_virtio_mem_backend_config_t *config,
        uint64_t addr, uint64_t region_size,
        uint64_t usable_region_size, uint64_t requested_size)
{
    if(config == NULL) return;
    config->addr = addr;
    config->region_size = region_size;
    config->usable_region_size = usable_region_size;
    config->requested_size = requested_size;
}

void hs_common_virtio_mem_backend_config_get_region(
        const hs_common_virtio_mem_backend_config_t *config,
        uint64_t *addr, uint64_t *region_size,
        uint64_t *usable_region_size, uint64_t *requested_size)
{
    if(addr != NULL) *addr = config != NULL ? config->addr : 0u;
    if(region_size != NULL)
    {
        *region_size = config != NULL ? config->region_size : 0u;
    }
    if(usable_region_size != NULL)
    {
        *usable_region_size = config != NULL ? config->usable_region_size : 0u;
    }
    if(requested_size != NULL)
    {
        *requested_size = config != NULL ? config->requested_size : 0u;
    }
}

void hs_common_virtio_mem_backend_config_set_features(
        hs_common_virtio_mem_backend_config_t *config,
        uint8_t unplugged_inaccessible, uint8_t require_unplugged_inaccessible,
        uint8_t supports_persistent_suspend)
{
    if(config == NULL) return;
    config->unplugged_inaccessible = unplugged_inaccessible;
    config->require_unplugged_inaccessible = require_unplugged_inaccessible;
    config->supports_persistent_suspend = supports_persistent_suspend;
}

void hs_common_virtio_mem_backend_config_get_features(
        const hs_common_virtio_mem_backend_config_t *config,
        uint8_t *unplugged_inaccessible, uint8_t *require_unplugged_inaccessible,
        uint8_t *supports_persistent_suspend)
{
    if(unplugged_inaccessible != NULL)
    {
        *unplugged_inaccessible = config != NULL ?
                config->unplugged_inaccessible : 0u;
    }
    if(require_unplugged_inaccessible != NULL)
    {
        *require_unplugged_inaccessible = config != NULL ?
                config->require_unplugged_inaccessible : 0u;
    }
    if(supports_persistent_suspend != NULL)
    {
        *supports_persistent_suspend = config != NULL ?
                config->supports_persistent_suspend : 0u;
    }
}
