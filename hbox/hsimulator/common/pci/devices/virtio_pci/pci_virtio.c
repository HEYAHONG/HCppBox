/***************************************************************
 * Name:      pci_virtio.c
 * Purpose:   实现virtio-pci设备（复用virtio mmio状态与设备核心）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_virtio.h"
#include "pci_virtio_internal.h"
#include "../../pci_msi.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

typedef struct hs_common_pci_virtio_registry_entry
{
    hs_common_virtio_device_t *vdev;
    hs_common_pci_virtio_t *pdev;
} hs_common_pci_virtio_registry_entry_t;

static hs_common_pci_virtio_registry_entry_t
        hs_common_pci_virtio_registry[HS_COMMON_PCI_VIRTIO_MAX];

static hs_common_pci_virtio_t *hs_common_pci_virtio_registry_find(
        hs_common_virtio_device_t *vdev)
{
    for(uint32_t i = 0; i < HS_COMMON_PCI_VIRTIO_MAX; i++)
    {
        if(hs_common_pci_virtio_registry[i].vdev == vdev &&
           hs_common_pci_virtio_registry[i].pdev != NULL)
        {
            return hs_common_pci_virtio_registry[i].pdev;
        }
    }
    return NULL;
}

static bool hs_common_pci_virtio_registry_add(hs_common_virtio_device_t *vdev,
        hs_common_pci_virtio_t *pdev)
{
    for(uint32_t i = 0; i < HS_COMMON_PCI_VIRTIO_MAX; i++)
    {
        if(hs_common_pci_virtio_registry[i].pdev == NULL)
        {
            hs_common_pci_virtio_registry[i].vdev = vdev;
            hs_common_pci_virtio_registry[i].pdev = pdev;
            return true;
        }
    }
    return false;
}

static void hs_common_pci_virtio_registry_remove(hs_common_virtio_device_t *vdev,
        hs_common_pci_virtio_t *pdev)
{
    for(uint32_t i = 0; i < HS_COMMON_PCI_VIRTIO_MAX; i++)
    {
        if(hs_common_pci_virtio_registry[i].vdev == vdev &&
           hs_common_pci_virtio_registry[i].pdev == pdev)
        {
            hs_common_pci_virtio_registry[i].vdev = NULL;
            hs_common_pci_virtio_registry[i].pdev = NULL;
        }
    }
}

static void hs_common_pci_virtio_vdev_irq_cb(hs_common_virtio_device_t *vdev,
        bool level)
{
    hs_common_pci_virtio_t *pdev = hs_common_pci_virtio_registry_find(vdev);
    if(pdev == NULL)
    {
        return;
    }
    pdev->flags.virtio_irq_pending = 1;
    pdev->flags.virtio_irq_level = level ? 1u : 0u;
}

static hs_common_pci_error_t hs_common_pci_virtio_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_bar_add(dev, 0, HS_COMMON_PCI_VIRTIO_BAR0_SIZE, 0);
}

static bool hs_common_pci_virtio_ops_bar_access_valid(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    if(dev == NULL || dev->usr == NULL || bar != 0 || offset >= HS_COMMON_PCI_VIRTIO_BAR0_SIZE ||
       (uint64_t)width > (uint64_t)HS_COMMON_PCI_VIRTIO_BAR0_SIZE - offset)
    {
        return false;
    }
    hs_common_pci_virtio_t *pdev = (hs_common_pci_virtio_t *)dev->usr;
    if(offset < HS_COMMON_PCI_VIRTIO_REGION_ISR)
    {
        if(offset >= HS_COMMON_PCI_VIRTIO_COMMON_SIZE ||
           (uint64_t)width > (uint64_t)HS_COMMON_PCI_VIRTIO_COMMON_SIZE - offset)
        {
            return false;
        }
        if(width == 8u)
        {
            return offset == HS_COMMON_PCI_VIRTIO_COMMON_Q_DESC ||
                   offset == HS_COMMON_PCI_VIRTIO_COMMON_Q_DRIVER ||
                   offset == HS_COMMON_PCI_VIRTIO_COMMON_Q_DEVICE;
        }
        return width == 1u || width == 2u || width == 4u;
    }
    if(offset == HS_COMMON_PCI_VIRTIO_REGION_ISR)
    {
        return width == 1u;
    }
    if(offset >= HS_COMMON_PCI_VIRTIO_REGION_NOTIFY)
    {
        if((width != 2u && width != 4u) ||
           ((offset - HS_COMMON_PCI_VIRTIO_REGION_NOTIFY) % 4u) != 0)
        {
            return false;
        }
        return true;
    }
    if(offset >= HS_COMMON_PCI_VIRTIO_REGION_DEVICE)
    {
        if(offset >= HS_COMMON_PCI_VIRTIO_REGION_DEVICE + pdev->config_size)
        {
            return false;
        }
        if((uint64_t)width > (uint64_t)(HS_COMMON_PCI_VIRTIO_REGION_DEVICE +
                pdev->config_size) - offset)
        {
            return false;
        }
        return width == 1u || width == 2u || width == 4u;
    }
    return false;
}

static uint64_t hs_common_pci_virtio_ops_bar_read(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_virtio_t *pdev = (hs_common_pci_virtio_t *)dev->usr;
    hs_common_virtio_device_t *vdev = pdev->vdev;
    if(vdev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_lock(vdev);
    uint64_t value = 0;
    if(offset < HS_COMMON_PCI_VIRTIO_REGION_ISR)
    {
        value = hs_common_pci_virtio_common_read_locked(pdev, (uint32_t)offset, width);
    }
    else if(offset == HS_COMMON_PCI_VIRTIO_REGION_ISR && width == 1u)
    {
        uint32_t status = hs_common_virtio_device_interrupt_status_get_locked(vdev);
        hs_common_virtio_device_interrupt_ack_locked(vdev, status);
        value = status & 0xffu;
    }
    else if(offset >= HS_COMMON_PCI_VIRTIO_REGION_DEVICE &&
            offset < HS_COMMON_PCI_VIRTIO_REGION_DEVICE + pdev->config_size)
    {
        value = hs_common_pci_virtio_config_read_locked(pdev,
                (uint32_t)(offset - HS_COMMON_PCI_VIRTIO_REGION_DEVICE), width);
    }
    hs_common_virtio_device_unlock_and_flush(vdev);
    return value;
}

static void hs_common_pci_virtio_ops_bar_write(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_virtio_t *pdev = (hs_common_pci_virtio_t *)dev->usr;
    hs_common_virtio_device_t *vdev = pdev->vdev;
    if(vdev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(vdev);
    if(offset < HS_COMMON_PCI_VIRTIO_REGION_ISR)
    {
        hs_common_pci_virtio_common_write_locked(pdev, (uint32_t)offset, width, data);
    }
    else if(offset >= HS_COMMON_PCI_VIRTIO_REGION_DEVICE &&
            offset < HS_COMMON_PCI_VIRTIO_REGION_DEVICE + pdev->config_size)
    {
        hs_common_pci_virtio_config_write_locked(pdev,
                (uint32_t)(offset - HS_COMMON_PCI_VIRTIO_REGION_DEVICE), width, data);
    }
    else if(offset >= HS_COMMON_PCI_VIRTIO_REGION_NOTIFY)
    {
        uint32_t queue_index = (uint32_t)((offset - HS_COMMON_PCI_VIRTIO_REGION_NOTIFY) /
                HS_COMMON_PCI_VIRTIO_NOTIFY_MULTIPLIER);
        if(queue_index < vdev->queue_count_max)
        {
            uint32_t raw = queue_index;
            bool notify_ok = true;
            if(width == 4u &&
               hs_common_virtio_device_feature_negotiated_locked(vdev,
                       HS_COMMON_VIRTIO_F_NOTIFICATION_DATA))
            {
                if(((uint32_t)data & 0xffffu) != queue_index)
                {
                    notify_ok = false;
                }
                else
                {
                    raw = (uint32_t)data;
                }
            }
            if(notify_ok)
            {
                hs_common_virtio_device_queue_notify_locked(vdev, raw);
            }
        }
    }
    hs_common_virtio_device_unlock_and_flush(vdev);
}

static void hs_common_pci_virtio_sync_irq_locked(hs_common_pci_virtio_t *pdev)
{
    if(pdev == NULL)
    {
        return;
    }
    if(pdev->flags.virtio_irq_pending)
    {
        bool level = (pdev->flags.virtio_irq_level != 0);
        pdev->flags.virtio_irq_pending = 0;
        (void)hs_common_pci_irq_set_locked(&pdev->ep.dev, 0, level);
    }
}

static void hs_common_pci_virtio_ops_flush(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_virtio_t *pdev = (hs_common_pci_virtio_t *)dev->usr;
    if(pdev->flags.virtio_irq_pending)
    {
        bool level = (pdev->flags.virtio_irq_level != 0);
        pdev->flags.virtio_irq_pending = 0;
        (void)hs_common_pci_device_irq_set(&pdev->ep.dev, 0, level);
    }
}

static hs_common_pci_error_t hs_common_pci_virtio_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_virtio_t *pdev = (hs_common_pci_virtio_t *)dev->usr;
    if(pdev->vdev == NULL)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_virtio_device_lock(pdev->vdev);
    hs_common_virtio_mmio_reset_sync_locked(&pdev->mmio);
    hs_common_virtio_device_unlock_and_flush(pdev->vdev);
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_virtio_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_virtio_t *pdev = (hs_common_pci_virtio_t *)dev->usr;
    if(pdev->vdev == NULL)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_virtio_error_t verr = hs_common_virtio_mmio_loop(&pdev->mmio);
    hs_common_pci_virtio_sync_irq_locked(pdev);
    if(verr != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_PCI_ERR_IO;
    }
    return HS_COMMON_PCI_OK;
}

static const hs_common_pci_device_ops_t hs_common_pci_virtio_ops =
{
    hs_common_pci_virtio_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_virtio_ops_bar_read,
    hs_common_pci_virtio_ops_bar_write,
    hs_common_pci_virtio_ops_bar_access_valid,
    hs_common_pci_virtio_ops_reset,
    hs_common_pci_virtio_ops_loop,
    hs_common_pci_virtio_ops_flush
};

static bool hs_common_pci_virtio_lock_same(const hs_common_pci_lock_t *pci_lock,
        const hs_common_virtio_lock_t *virtio_lock)
{
    if(pci_lock == NULL || virtio_lock == NULL)
    {
        return false;
    }
    if(pci_lock->lock == NULL || pci_lock->unlock == NULL ||
       virtio_lock->lock == NULL || virtio_lock->unlock == NULL)
    {
        return false;
    }
    if(pci_lock->usr != virtio_lock->usr)
    {
        return false;
    }
    union
    {
        void (*pci)(hs_common_pci_lock_t *);
        void (*virtio)(hs_common_virtio_lock_t *);
    } a, b;
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    a.pci = pci_lock->lock;
    b.virtio = virtio_lock->lock;
    if(memcmp(&a, &b, sizeof(a)) != 0)
    {
        return false;
    }
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    a.pci = pci_lock->unlock;
    b.virtio = virtio_lock->unlock;
    return memcmp(&a, &b, sizeof(a)) == 0;
}

size_t hs_common_pci_virtio_get_size(void)
{
    return sizeof(hs_common_pci_virtio_t);
}

hs_common_pci_error_t hs_common_pci_virtio_init(hs_common_pci_virtio_t *dev,
        const hs_common_pci_virtio_config_t *cfg)
{
    if(dev == NULL || cfg == NULL || cfg->vdev == NULL ||
       !cfg->vdev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_t *vdev = cfg->vdev;
    uint32_t version = cfg->transport_version;
    if(version == 0)
    {
        version = vdev->transport_version;
    }
    if(version != HS_COMMON_VIRTIO_MMIO_VERSION_2 &&
       version != HS_COMMON_VIRTIO_MMIO_VERSION_3)
    {
        return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
    }
    if(vdev->flags.transport_bound)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(hs_common_pci_virtio_registry_find(vdev) != NULL)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(hs_common_pci_virtio_lock_same(&cfg->lock, &vdev->lock))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->vdev = vdev;
    dev->flags.msi_enable = cfg->msi_enable ? 1u : 0u;
    uint32_t config_size = hs_common_virtio_device_config_size_get(vdev);
    if(config_size == 0)
    {
        config_size = 1;
    }
    if(config_size > 0x1000u)
    {
        config_size = 0x1000u;
    }
    dev->config_size = config_size;
    hs_common_virtio_error_t verr = hs_common_virtio_mmio_init(&dev->mmio, vdev, version);
    if(verr != HS_COMMON_VIRTIO_OK)
    {
        memset(dev, 0, sizeof(*dev));
        return HS_COMMON_PCI_ERR_STATE;
    }
    dev->old_irq = vdev->irq;
    dev->old_irq_usr = vdev->irq_usr;
    vdev->irq = hs_common_pci_virtio_vdev_irq_cb;
    vdev->irq_usr = dev;
    if(!hs_common_pci_virtio_registry_add(vdev, dev))
    {
        vdev->irq = dev->old_irq;
        vdev->irq_usr = dev->old_irq_usr;
        hs_common_virtio_mmio_deinit(&dev->mmio);
        memset(dev, 0, sizeof(*dev));
        return HS_COMMON_PCI_ERR_FULL;
    }
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_virtio_ops;
    epcfg.usr = dev;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_VIRTIO_VENDOR_ID : cfg->vendor_id;
    epcfg.device_id = cfg->device_id;
    if(epcfg.device_id == 0)
    {
        epcfg.device_id = (uint16_t)(HS_COMMON_PCI_VIRTIO_DEVICE_ID_BASE + vdev->device_id);
    }
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = (cfg->revision == 0) ? HS_COMMON_PCI_VIRTIO_REVISION : cfg->revision;
    epcfg.prog_if = cfg->prog_if;
    epcfg.subclass = cfg->subclass;
    epcfg.class_code = cfg->class_code;
    if(epcfg.class_code == 0)
    {
        hs_common_pci_virtio_default_class(vdev->device_id, &epcfg.class_code,
                &epcfg.subclass, &epcfg.prog_if);
    }
    epcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    epcfg.pcie = 0;
    epcfg.pcie_cfg = NULL;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&dev->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_pci_virtio_registry_remove(vdev, dev);
        vdev->irq = dev->old_irq;
        vdev->irq_usr = dev->old_irq_usr;
        hs_common_virtio_mmio_deinit(&dev->mmio);
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    hs_common_pci_device_t *pci_dev = &dev->ep.dev;
    err = hs_common_pci_virtio_add_vendor_cap(pci_dev,
            HS_COMMON_PCI_VIRTIO_CFG_TYPE_COMMON, HS_COMMON_PCI_VIRTIO_REGION_COMMON,
            HS_COMMON_PCI_VIRTIO_COMMON_SIZE);
    if(err == HS_COMMON_PCI_OK)
    {
        err = hs_common_pci_virtio_add_vendor_cap(pci_dev,
                HS_COMMON_PCI_VIRTIO_CFG_TYPE_NOTIFY, HS_COMMON_PCI_VIRTIO_REGION_NOTIFY,
                0x1000u);
    }
    if(err == HS_COMMON_PCI_OK)
    {
        err = hs_common_pci_virtio_add_vendor_cap(pci_dev,
                HS_COMMON_PCI_VIRTIO_CFG_TYPE_ISR, HS_COMMON_PCI_VIRTIO_REGION_ISR, 1u);
    }
    if(err == HS_COMMON_PCI_OK)
    {
        err = hs_common_pci_virtio_add_vendor_cap(pci_dev,
                HS_COMMON_PCI_VIRTIO_CFG_TYPE_DEVICE, HS_COMMON_PCI_VIRTIO_REGION_DEVICE,
                dev->config_size);
    }
    if(err == HS_COMMON_PCI_OK && cfg->msi_enable)
    {
        hs_common_pci_msi_config_t mcfg;
        memset(&mcfg, 0, sizeof(mcfg));
        mcfg.vector_count = 1;
        mcfg.maskable = 1;
        err = hs_common_pci_msi_init(pci_dev, &mcfg, NULL);
    }
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_pci_endpoint_deinit(&dev->ep);
        hs_common_pci_virtio_registry_remove(vdev, dev);
        vdev->irq = dev->old_irq;
        vdev->irq_usr = dev->old_irq_usr;
        hs_common_virtio_mmio_deinit(&dev->mmio);
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    dev->flags.initialized = 1;
    if(vdev->flags.irq_line != 0)
    {
        dev->flags.virtio_irq_pending = 1;
        dev->flags.virtio_irq_level = 1;
        hs_common_pci_virtio_ops_flush(&dev->ep.dev);
    }
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_virtio_deinit(hs_common_pci_virtio_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_t *vdev = dev->vdev;
    hs_common_virtio_irq_callback_t old_irq = dev->old_irq;
    if(dev->flags.initialized)
    {
        if(vdev != NULL)
        {
            hs_common_pci_virtio_registry_remove(vdev, dev);
            vdev->irq = dev->old_irq;
            vdev->irq_usr = dev->old_irq_usr;
        }
        hs_common_pci_endpoint_deinit(&dev->ep);
        hs_common_virtio_mmio_deinit(&dev->mmio);
        if(vdev != NULL && old_irq != NULL && vdev->flags.irq_line != 0)
        {
            old_irq(vdev, true);
        }
    }
    memset(dev, 0, sizeof(*dev));
}

hs_common_pci_error_t hs_common_pci_virtio_loop(hs_common_pci_virtio_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    return hs_common_pci_endpoint_loop(&dev->ep);
}

hs_common_pci_device_t *hs_common_pci_virtio_device_get(hs_common_pci_virtio_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ep.dev;
}
