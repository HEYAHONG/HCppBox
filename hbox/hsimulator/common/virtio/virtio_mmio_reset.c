/***************************************************************
 * Name:      virtio_mmio_reset.c
 * Purpose:   实现virtio MMIO复位公共编排
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio.h"
#include "virtio_mmio_v1.h"
#include "virtio_mmio_v2.h"
#include "virtio_mmio_v3.h"

void hs_common_virtio_mmio_reset_state_locked(hs_common_virtio_mmio_t *mmio)
{
    if(mmio == NULL)
    {
        return;
    }
    mmio->device_features_sel = 0;
    mmio->driver_features_sel = 0;
    mmio->queue_sel = 0;
    mmio->host_features_sel = 0;
    mmio->guest_features_sel = 0;
    mmio->shm_sel = HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE;
    mmio->guest_page_size = 0;
}

void hs_common_virtio_mmio_reset_sync_locked(hs_common_virtio_mmio_t *mmio)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_reset_locked(mmio->dev);
    hs_common_virtio_mmio_reset_state_locked(mmio);
    mmio->flags.reset_pending = 0;
}

void hs_common_virtio_mmio_reset_status_zero_locked(hs_common_virtio_mmio_t *mmio)
{
    if(mmio == NULL)
    {
        return;
    }
    switch(mmio->version)
    {
    case HS_COMMON_VIRTIO_MMIO_VERSION_1:
        hs_common_virtio_mmio_v1_status_zero_locked(mmio);
        break;
    case HS_COMMON_VIRTIO_MMIO_VERSION_2:
        hs_common_virtio_mmio_v2_status_zero_locked(mmio);
        break;
    case HS_COMMON_VIRTIO_MMIO_VERSION_3:
        hs_common_virtio_mmio_v3_status_zero_locked(mmio);
        break;
    default:
        break;
    }
}

void hs_common_virtio_mmio_queue_reset_write_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q)
{
    if(mmio == NULL || q == NULL)
    {
        return;
    }
    if(mmio->version == HS_COMMON_VIRTIO_MMIO_VERSION_2)
    {
        hs_common_virtio_mmio_v2_queue_reset_locked(mmio, q);
    }
    else if(mmio->version == HS_COMMON_VIRTIO_MMIO_VERSION_3)
    {
        hs_common_virtio_mmio_v3_queue_reset_locked(mmio, q);
    }
}
