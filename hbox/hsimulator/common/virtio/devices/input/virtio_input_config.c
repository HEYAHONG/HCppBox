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

hs_common_virtio_error_t virtio_input_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    (void)dev;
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

hs_common_virtio_error_t virtio_input_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_input_config_size_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    (void)dev;
    return HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE;
}

static const hs_common_virtio_input_cfg_entry_t *hs_common_virtio_input_cfg_find_locked(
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

bool virtio_input_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    image[0] = self->cfg_select;
    image[1] = self->cfg_subsel;
    uint8_t sz = 0;
    const hs_common_virtio_input_cfg_entry_t *e =
            hs_common_virtio_input_cfg_find_locked(self, self->cfg_select, self->cfg_subsel, &sz);
    if(e != NULL && sz > 0)
    {
        image[2] = sz;
        uint32_t copy = sz > 128u ? 128u : sz;
        memcpy(image + 8, e->data, copy);
    }
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_input_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE)
    {
        return false;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&self->base))
    {
        return false;
    }
    uint8_t ns = self->cfg_select;
    uint8_t nu = self->cfg_subsel;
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
    if(ns == self->cfg_select && nu == self->cfg_subsel)
    {
        return true;
    }
    uint8_t os = self->cfg_select;
    uint8_t ou = self->cfg_subsel;
    self->cfg_select = ns;
    self->cfg_subsel = nu;
    if(hs_common_virtio_device_config_generation_bump_locked(&self->base) !=
       HS_COMMON_VIRTIO_OK)
    {
        self->cfg_select = os;
        self->cfg_subsel = ou;
        return false;
    }
    return true;
}
