/***************************************************************
 * Name:      virtio_iommu_domain.c
 * Purpose:   实现virtio-iommu端点、域与映射静态表
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_iommu_internal.h"
#include <string.h>

hs_common_virtio_iommu_endpoint_t *virtio_iommu_endpoint_find_locked(
        hs_common_virtio_iommu_t *dev, uint32_t endpoint_id)
{
    if(dev == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS; i++)
    {
        if(dev->endpoints[i].used != 0 &&
           dev->endpoints[i].endpoint_id == endpoint_id)
        {
            return &dev->endpoints[i];
        }
    }
    return NULL;
}

int virtio_iommu_endpoint_alloc_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return -1;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS; i++)
    {
        if(dev->endpoints[i].used == 0)
        {
            return (int)i;
        }
    }
    return -1;
}

int virtio_iommu_endpoint_exists_locked(hs_common_virtio_iommu_t *dev,
        uint32_t endpoint_id)
{
    if(dev == NULL)
    {
        return -1;
    }
    if(virtio_iommu_endpoint_find_locked(dev, endpoint_id) != NULL)
    {
        return 1;
    }
    if(dev->backend != NULL && dev->backend->endpoint_exists != NULL)
    {
        int ret = dev->backend->endpoint_exists(dev->backend->usr, endpoint_id);
        if(ret < 0)
        {
            return ret;
        }
        return ret > 0 ? 1 : 0;
    }
    return 0;
}

hs_common_virtio_iommu_domain_t *virtio_iommu_domain_find_locked(
        hs_common_virtio_iommu_t *dev, uint32_t domain_id)
{
    if(dev == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS; i++)
    {
        if(dev->domains[i].used != 0 && dev->domains[i].domain_id == domain_id)
        {
            return &dev->domains[i];
        }
    }
    return NULL;
}

int virtio_iommu_domain_alloc_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return -1;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS; i++)
    {
        if(dev->domains[i].used == 0)
        {
            return (int)i;
        }
    }
    return -1;
}

void virtio_iommu_domain_destroy_locked(hs_common_virtio_iommu_t *dev, uint32_t domain_id)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS; i++)
    {
        if(dev->domains[i].used != 0 && dev->domains[i].domain_id == domain_id)
        {
            memset(&dev->domains[i], 0, sizeof(dev->domains[i]));
            break;
        }
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS; i++)
    {
        if(dev->mappings[i].used != 0 &&
           dev->mappings[i].domain_id == domain_id)
        {
            memset(&dev->mappings[i], 0, sizeof(dev->mappings[i]));
        }
    }
}

int virtio_iommu_mapping_alloc_locked(hs_common_virtio_iommu_t *dev)
{
    if(dev == NULL)
    {
        return -1;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS; i++)
    {
        if(dev->mappings[i].used == 0)
        {
            return (int)i;
        }
    }
    return -1;
}
