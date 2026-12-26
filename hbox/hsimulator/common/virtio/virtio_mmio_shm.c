/***************************************************************
 * Name:      virtio_mmio_shm.c
 * Purpose:   实现virtio MMIO共享内存寄存器
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio.h"

bool hs_common_virtio_mmio_shm_region_get_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t shmid, uint64_t *base, uint64_t *length)
{
    if(mmio == NULL || mmio->dev == NULL || mmio->dev->ops == NULL ||
       shmid == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE)
    {
        return false;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    const hs_common_virtio_device_ops_t *ops = dev->ops;
    if(ops->get_shm_region != NULL)
    {
        uint64_t b = 0;
        uint64_t l = 0;
        if(!ops->get_shm_region(dev->usr, dev, shmid, &b, &l))
        {
            return false;
        }
        if(l == 0 || !hs_common_virtio_range_valid(b, l))
        {
            return false;
        }
        if(base != NULL)
        {
            *base = b;
        }
        if(length != NULL)
        {
            *length = l;
        }
        return true;
    }
    if(ops->shm_regions == NULL)
    {
        return false;
    }
    for(uint32_t i = 0; i < ops->shm_count; i++)
    {
        const hs_common_virtio_shm_region_t *r = &ops->shm_regions[i];
        if(r->id == shmid)
        {
            if(r->length == 0 || !hs_common_virtio_range_valid(r->base, r->length))
            {
                return false;
            }
            if(base != NULL)
            {
                *base = r->base;
            }
            if(length != NULL)
            {
                *length = r->length;
            }
            return true;
        }
    }
    return false;
}

uint32_t hs_common_virtio_mmio_shm_reg_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return 0;
    }
    uint64_t base = 0;
    uint64_t length = 0;
    bool exists = hs_common_virtio_mmio_shm_region_get_locked(mmio, mmio->shm_sel,
            &base, &length);
    if(!exists)
    {
        switch(offset)
        {
        case 0x0b0u:
        case 0x0b4u:
        case 0x0b8u:
        case 0x0bcu:
            return 0xffffffffu;
        default:
            return 0;
        }
    }
    switch(offset)
    {
    case 0x0b0u:
        return (uint32_t)(length & 0xffffffffu);
    case 0x0b4u:
        return (uint32_t)(length >> 32);
    case 0x0b8u:
        return (uint32_t)(base & 0xffffffffu);
    case 0x0bcu:
        return (uint32_t)(base >> 32);
    default:
        return 0;
    }
}

void hs_common_virtio_mmio_shm_sel_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t data)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(mmio->dev))
    {
        return;
    }
    mmio->shm_sel = data;
}
