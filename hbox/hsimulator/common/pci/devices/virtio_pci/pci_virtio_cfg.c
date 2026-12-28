/***************************************************************
 * Name:      pci_virtio_cfg.c
 * Purpose:   实现virtio-pci配置空间、capability与common/device配置访问
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_virtio_internal.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

static hs_common_virtio_queue_t *hs_common_pci_virtio_selected_queue_locked(
        hs_common_pci_virtio_t *pdev)
{
    hs_common_virtio_device_t *vdev = pdev->vdev;
    uint32_t idx = pdev->mmio.queue_sel;
    if(vdev == NULL || idx >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return NULL;
    }
    hs_common_virtio_device_queue_refresh_locked(vdev, idx);
    hs_common_virtio_queue_t *q = &vdev->queues[idx];
    if(idx >= vdev->queue_count_max || q->size_max == 0 || q->role == 0)
    {
        return NULL;
    }
    return q;
}

static bool hs_common_pci_virtio_queue_reset_supported_locked(
        hs_common_pci_virtio_t *pdev, hs_common_virtio_queue_t *q)
{
    if(pdev == NULL || pdev->vdev == NULL || q == NULL ||
       q->size_max == 0 || q->role == 0)
    {
        return false;
    }
    hs_common_virtio_device_t *vdev = pdev->vdev;
    if(!hs_common_virtio_device_feature_negotiated_locked(vdev,
            HS_COMMON_VIRTIO_F_RING_RESET))
    {
        return false;
    }
    if(vdev->flags.resetting || vdev->flags.suspended ||
       vdev->flags.suspend_pending || vdev->flags.resume_pending)
    {
        return false;
    }
    return true;
}

uint64_t hs_common_pci_virtio_common_read_locked(
        hs_common_pci_virtio_t *pdev, uint32_t offset, uint8_t width)
{
    hs_common_virtio_device_t *vdev = pdev->vdev;
    if(vdev == NULL)
    {
        return 0;
    }
    hs_common_virtio_queue_t *q = hs_common_pci_virtio_selected_queue_locked(pdev);
    switch(offset)
    {
    case HS_COMMON_PCI_VIRTIO_COMMON_DFSELECT:
        return (width == 4u) ? pdev->mmio.device_features_sel : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_DF:
        if(width == 4u)
        {
            uint32_t sel = pdev->mmio.device_features_sel;
            if(sel < HS_COMMON_VIRTIO_FEATURE_WORDS)
            {
                return vdev->host_features.word[sel];
            }
        }
        return 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_GFSELECT:
        return (width == 4u) ? pdev->mmio.driver_features_sel : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_GF:
        if(width == 4u)
        {
            uint32_t sel = pdev->mmio.driver_features_sel;
            if(sel < HS_COMMON_VIRTIO_FEATURE_WORDS)
            {
                return vdev->guest_features.word[sel];
            }
        }
        return 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_MSIX:
        return (width == 2u) ? HS_COMMON_PCI_VIRTIO_ISR_NO_VECTOR : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_NUMQ:
        if(width == 2u)
        {
            return (vdev->queue_count_max > 0xffffu) ? 0xffffu : vdev->queue_count_max;
        }
        return 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_STATUS:
        return (width == 1u) ? vdev->status : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_CFGGEN:
        return (width == 1u) ? (vdev->config_generation & 0xffu) : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_SELECT:
        return (width == 2u) ? (pdev->mmio.queue_sel & 0xffffu) : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_SIZE:
        if(width == 2u && q != NULL)
        {
            uint32_t size = (q->size != 0) ? q->size : q->size_max;
            return size & 0xffffu;
        }
        return 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_MSIX:
        return (width == 2u) ? HS_COMMON_PCI_VIRTIO_ISR_NO_VECTOR : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_ENABLE:
        return (width == 2u && q != NULL && q->flags.ready) ? 1u : 0u;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_NOFF:
        return (width == 2u) ? (pdev->mmio.queue_sel & 0xffffu) : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DESC:
        if(q == NULL)
        {
            return 0;
        }
        return (width == 4u) ? (q->desc_addr & 0xffffffffu) : (width == 8u ? q->desc_addr : 0);
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DESC + 4u:
        return (width == 4u && q != NULL) ? (q->desc_addr >> 32) : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DRIVER:
        if(q == NULL)
        {
            return 0;
        }
        return (width == 4u) ? (q->driver_addr & 0xffffffffu) :
               (width == 8u ? q->driver_addr : 0);
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DRIVER + 4u:
        return (width == 4u && q != NULL) ? (q->driver_addr >> 32) : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DEVICE:
        if(q == NULL)
        {
            return 0;
        }
        return (width == 4u) ? (q->device_addr & 0xffffffffu) :
               (width == 8u ? q->device_addr : 0);
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DEVICE + 4u:
        return (width == 4u && q != NULL) ? (q->device_addr >> 32) : 0;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_RESET:
        if(width == 2u && hs_common_pci_virtio_queue_reset_supported_locked(pdev, q))
        {
            return q->flags.resetting ? 1u : 0u;
        }
        return 0;
    default:
        return 0;
    }
}

static void hs_common_pci_virtio_queue_addr_write_locked(hs_common_virtio_queue_t *q,
        uint32_t which, uint32_t offset, uint8_t width, uint64_t data)
{
    if(q == NULL || q->flags.ready || q->flags.resetting)
    {
        return;
    }
    uint32_t base = (which == 0) ? HS_COMMON_PCI_VIRTIO_COMMON_Q_DESC :
                    (which == 1) ? HS_COMMON_PCI_VIRTIO_COMMON_Q_DRIVER :
                    HS_COMMON_PCI_VIRTIO_COMMON_Q_DEVICE;
    uint32_t lo = (uint32_t)(data & 0xffffffffu);
    uint32_t hi = (uint32_t)(data >> 32);
    if(offset == base)
    {
        if(width == 8u)
        {
            if(which == 0)
            {
                (void)hs_common_virtio_queue_set_desc_low_locked(q, lo);
                (void)hs_common_virtio_queue_set_desc_high_locked(q, hi);
            }
            else if(which == 1)
            {
                (void)hs_common_virtio_queue_set_driver_low_locked(q, lo);
                (void)hs_common_virtio_queue_set_driver_high_locked(q, hi);
            }
            else
            {
                (void)hs_common_virtio_queue_set_device_low_locked(q, lo);
                (void)hs_common_virtio_queue_set_device_high_locked(q, hi);
            }
        }
        else if(width == 4u)
        {
            if(which == 0)
            {
                (void)hs_common_virtio_queue_set_desc_low_locked(q, lo);
            }
            else if(which == 1)
            {
                (void)hs_common_virtio_queue_set_driver_low_locked(q, lo);
            }
            else
            {
                (void)hs_common_virtio_queue_set_device_low_locked(q, lo);
            }
        }
    }
    else if(offset == base + 4u && width == 4u)
    {
        if(which == 0)
        {
            (void)hs_common_virtio_queue_set_desc_high_locked(q, lo);
        }
        else if(which == 1)
        {
            (void)hs_common_virtio_queue_set_driver_high_locked(q, lo);
        }
        else
        {
            (void)hs_common_virtio_queue_set_device_high_locked(q, lo);
        }
    }
}

void hs_common_pci_virtio_common_write_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width, uint64_t data)
{
    hs_common_virtio_device_t *vdev = pdev->vdev;
    if(vdev == NULL)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(vdev) &&
       offset != HS_COMMON_PCI_VIRTIO_COMMON_STATUS)
    {
        return;
    }
    hs_common_virtio_queue_t *q = hs_common_pci_virtio_selected_queue_locked(pdev);
    switch(offset)
    {
    case HS_COMMON_PCI_VIRTIO_COMMON_DFSELECT:
        if(width == 4u)
        {
            pdev->mmio.device_features_sel = (uint32_t)data;
        }
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_GFSELECT:
        if(width == 4u)
        {
            pdev->mmio.driver_features_sel = (uint32_t)data;
        }
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_GF:
        if(width == 4u)
        {
            (void)hs_common_virtio_device_driver_features_write_locked(vdev,
                    pdev->mmio.driver_features_sel, (uint32_t)data);
        }
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_STATUS:
        if(width == 1u)
        {
            hs_common_virtio_mmio_regs_write_locked(&pdev->mmio, 0x070u,
                    (uint32_t)(data & 0xffu));
        }
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_SELECT:
        if(width == 2u && data <= 0xffffu)
        {
            pdev->mmio.queue_sel = (uint32_t)data;
        }
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_SIZE:
        if(width == 2u && q != NULL && !q->flags.ready && !q->flags.resetting)
        {
            (void)hs_common_virtio_queue_set_size_locked(q, (uint32_t)(data & 0xffffu));
        }
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_ENABLE:
        if(width == 2u && q != NULL && (data & 0xffffu) == 1u &&
           !q->flags.ready && !q->flags.resetting)
        {
            (void)hs_common_virtio_queue_enable_locked(q);
        }
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DESC:
        hs_common_pci_virtio_queue_addr_write_locked(q, 0, offset, width, data);
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DESC + 4u:
        hs_common_pci_virtio_queue_addr_write_locked(q, 0, offset, width, data);
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DRIVER:
        hs_common_pci_virtio_queue_addr_write_locked(q, 1, offset, width, data);
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DRIVER + 4u:
        hs_common_pci_virtio_queue_addr_write_locked(q, 1, offset, width, data);
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DEVICE:
        hs_common_pci_virtio_queue_addr_write_locked(q, 2, offset, width, data);
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_DEVICE + 4u:
        hs_common_pci_virtio_queue_addr_write_locked(q, 2, offset, width, data);
        break;
    case HS_COMMON_PCI_VIRTIO_COMMON_Q_RESET:
        if(width == 2u && q != NULL && (data & 1u) != 0 &&
           hs_common_pci_virtio_queue_reset_supported_locked(pdev, q))
        {
            hs_common_virtio_mmio_queue_reset_write_locked(&pdev->mmio, q);
        }
        break;
    default:
        break;
    }
}

uint64_t hs_common_pci_virtio_config_read_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width)
{
    if(width != 1u && width != 2u && width != 4u)
    {
        return 0;
    }
    if((uint64_t)offset + width > pdev->config_size)
    {
        return 0;
    }
    uint8_t buf[4] = {0, 0, 0, 0};
    if(hs_common_virtio_device_config_read_locked(pdev->vdev, offset, buf, width,
            false) != HS_COMMON_VIRTIO_OK)
    {
        return 0;
    }
    uint32_t value = 0;
    for(uint8_t i = 0; i < width; i++)
    {
        value |= ((uint32_t)buf[i]) << (i * 8u);
    }
    return value;
}

void hs_common_pci_virtio_config_write_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width, uint64_t data)
{
    if(width != 1u && width != 2u && width != 4u)
    {
        return;
    }
    if((uint64_t)offset + width > pdev->config_size)
    {
        return;
    }
    uint8_t buf[4] = {0, 0, 0, 0};
    for(uint8_t i = 0; i < width; i++)
    {
        buf[i] = (uint8_t)((data >> (i * 8u)) & 0xffu);
    }
    (void)hs_common_virtio_device_config_write_locked(pdev->vdev, offset, buf, width,
            false);
}

void hs_common_pci_virtio_default_class(uint8_t device_id, uint8_t *class_code,
        uint8_t *subclass, uint8_t *prog_if)
{
    *class_code = 0xff;
    *subclass = 0;
    *prog_if = 0;
    switch(device_id)
    {
    case HS_COMMON_VIRTIO_DEVICE_ID_NET:
        *class_code = 0x02;
        break;
    case HS_COMMON_VIRTIO_DEVICE_ID_BLK:
        *class_code = 0x01;
        break;
    case HS_COMMON_VIRTIO_DEVICE_ID_CONSOLE:
        *class_code = 0x07;
        *subclass = 0x80;
        break;
    default:
        break;
    }
}

hs_common_pci_error_t hs_common_pci_virtio_add_vendor_cap(
        hs_common_pci_device_t *dev, uint8_t cfg_type, uint32_t offset,
        uint32_t length)
{
    uint8_t cap_off = 0;
    hs_common_pci_error_t err = hs_common_pci_device_cap_add(dev,
            HS_COMMON_PCI_CAP_ID_VENDOR, HS_COMMON_PCI_VIRTIO_CAP_SIZE, &cap_off);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    dev->config[cap_off + HS_COMMON_PCI_VIRTIO_CAP_LEN_OFFSET] =
        HS_COMMON_PCI_VIRTIO_CAP_SIZE;
    dev->config[cap_off + HS_COMMON_PCI_VIRTIO_CAP_TYPE_OFFSET] = cfg_type;
    dev->config[cap_off + HS_COMMON_PCI_VIRTIO_CAP_BAR_OFFSET] = 0;
    dev->config[cap_off + HS_COMMON_PCI_VIRTIO_CAP_BAR_OFFSET + 1u] = 0;
    dev->config[cap_off + HS_COMMON_PCI_VIRTIO_CAP_BAR_OFFSET + 2u] = 0;
    dev->config[cap_off + HS_COMMON_PCI_VIRTIO_CAP_BAR_OFFSET + 3u] = 0;
    hs_common_pci_store_le32(&dev->config[cap_off +
            HS_COMMON_PCI_VIRTIO_CAP_OFFSET_OFFSET], offset);
    hs_common_pci_store_le32(&dev->config[cap_off +
            HS_COMMON_PCI_VIRTIO_CAP_LENGTH_OFFSET], length);
    return HS_COMMON_PCI_OK;
}

