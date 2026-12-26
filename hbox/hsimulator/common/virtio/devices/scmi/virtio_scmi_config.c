/***************************************************************
 * Name:      virtio_scmi_config.c
 * Purpose:   实现virtio-scmi特性、动态队列与共享内存
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scmi_internal.h"
#include <string.h>

bool virtio_scmi_neg_locked(const hs_common_virtio_scmi_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

hs_common_virtio_error_t virtio_scmi_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    (void)base;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    if(dev->caps.p2a_channels != 0)
    {
        hs_common_virtio_feature_set(out, VIRTIO_SCMI_F_P2A_CHANNELS);
    }
    if(dev->caps.shared_memory != 0 && dev->caps.shm_count > 0)
    {
        hs_common_virtio_feature_set(out, VIRTIO_SCMI_F_SHARED_MEMORY);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_scmi_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_scmi_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)legacy;
    if(usr != NULL && base != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(base);
    }
}

uint32_t virtio_scmi_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    if(dev == NULL)
    {
        return 0;
    }
    if(index == 0u)
    {
        return dev->cmdq_size;
    }
    if(index == 1u)
    {
        return hs_common_virtio_device_feature_negotiated_locked(base,
                VIRTIO_SCMI_F_P2A_CHANNELS) ? dev->eventq_size : 0;
    }
    return 0;
}

uint32_t virtio_scmi_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    if(dev == NULL)
    {
        return 0;
    }
    if(index == 0u)
    {
        return HS_COMMON_VIRTIO_SCMI_ROLE_CMD;
    }
    if(index == 1u &&
       hs_common_virtio_device_feature_negotiated_locked(base,
               VIRTIO_SCMI_F_P2A_CHANNELS))
    {
        return HS_COMMON_VIRTIO_SCMI_ROLE_EVENT;
    }
    return 0;
}

bool virtio_scmi_get_shm_region_cb(void *usr, const hs_common_virtio_device_t *base,
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    (void)base;
    if(dev == NULL)
    {
        return false;
    }
    uint32_t count = dev->caps.shm_count;
    if(count > HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS)
    {
        count = HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS;
    }
    for(uint32_t i = 0; i < count; i++)
    {
        if(dev->caps.shm[i].shmid == shmid)
        {
            if(dev->caps.shm[i].size == 0)
            {
                return false;
            }
            if(base_out != NULL)
            {
                *base_out = dev->caps.shm[i].base;
            }
            if(length_out != NULL)
            {
                *length_out = dev->caps.shm[i].size;
            }
            return true;
        }
    }
    return false;
}
