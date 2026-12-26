/***************************************************************
 * Name:      virtio_input_config.c
 * Purpose:   实现virtio-input配置空间与特性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_input_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_input_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    (void)usr;
    (void)base;
    if(out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_input_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_input_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE;
}

static const hs_common_virtio_input_cfg_entry_t *virtio_input_cfg_find_locked(
        const hs_common_virtio_input_t *dev, uint8_t select, uint8_t subsel,
        uint8_t *size_out)
{
    if(size_out != NULL)
    {
        *size_out = 0;
    }
    if(dev == NULL || select == HS_COMMON_VIRTIO_INPUT_CFG_UNSET)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < dev->cfg_entry_count; i++)
    {
        const hs_common_virtio_input_cfg_entry_t *e = &dev->cfg_entries[i];
        if(e->select == select && e->subsel == subsel)
        {
            if(e->size == 0)
            {
                return NULL;
            }
            if(size_out != NULL)
            {
                *size_out = e->size;
            }
            return e;
        }
    }
    return NULL;
}

bool virtio_input_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_input_t *dev = (hs_common_virtio_input_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    image[0] = dev->cfg_select;
    image[1] = dev->cfg_subsel;
    uint8_t sz = 0;
    const hs_common_virtio_input_cfg_entry_t *e =
            virtio_input_cfg_find_locked(dev, dev->cfg_select, dev->cfg_subsel, &sz);
    if(e != NULL && sz > 0)
    {
        image[2] = sz;
        uint32_t copy = sz > 128u ? 128u : sz;
        memcpy(image + 8, e->data, copy);
    }
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_input_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_input_t *dev = (hs_common_virtio_input_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE)
    {
        return false;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return false;
    }
    uint8_t ns = dev->cfg_select;
    uint8_t nu = dev->cfg_subsel;
    for(size_t i = 0; i < len; i++)
    {
        uint64_t pos = (uint64_t)offset + (uint64_t)i;
        if(pos == 0u)
        {
            ns = buf[i];
        }
        else if(pos == 1u)
        {
            nu = buf[i];
        }
    }
    if(ns == dev->cfg_select && nu == dev->cfg_subsel)
    {
        return true;
    }
    uint8_t os = dev->cfg_select;
    uint8_t ou = dev->cfg_subsel;
    dev->cfg_select = ns;
    dev->cfg_subsel = nu;
    if(hs_common_virtio_device_config_generation_bump_locked(&dev->base) !=
       HS_COMMON_VIRTIO_OK)
    {
        dev->cfg_select = os;
        dev->cfg_subsel = ou;
        return false;
    }
    return true;
}
