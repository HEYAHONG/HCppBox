/***************************************************************
 * Name:      pci_xhci.c
 * Purpose:   实现XHCI PCI封装设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_xhci.h"
#include "../../pci_msi.h"
#include "../../pci_msix.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

#define HS_COMMON_PCI_XHCI_BAR0_SIZE HS_COMMON_USB_XHCI_BAR0_SIZE
#define HS_COMMON_PCI_XHCI_VENDOR_ID 0x1b36u
#define HS_COMMON_PCI_XHCI_DEVICE_ID 0x000du
#define HS_COMMON_PCI_XHCI_REVISION 0x01u

static bool hs_common_pci_xhci_mem_read(void *usr, uint64_t addr, uint8_t *buf, size_t len)
{
    hs_common_pci_xhci_t *dev = (hs_common_pci_xhci_t *)usr;
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_pci_guest_mem_read(&dev->pci_mem, addr, buf, len) == HS_COMMON_PCI_OK;
}

static bool hs_common_pci_xhci_mem_write(void *usr, uint64_t addr, const uint8_t *buf, size_t len)
{
    hs_common_pci_xhci_t *dev = (hs_common_pci_xhci_t *)usr;
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_pci_guest_mem_write(&dev->pci_mem, addr, buf, len) == HS_COMMON_PCI_OK;
}

static void hs_common_pci_xhci_irq_cb(void *usr, bool level)
{
    hs_common_pci_xhci_t *dev = (hs_common_pci_xhci_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    dev->flags.usb_irq_pending = 1;
    dev->flags.usb_irq_level = level ? 1u : 0u;
}

static bool hs_common_pci_xhci_lock_same(const hs_common_pci_lock_t *pci_lock,
        const hs_common_usb_lock_t *usb_lock)
{
    if(pci_lock == NULL || usb_lock == NULL)
    {
        return false;
    }
    if(pci_lock->lock == NULL || pci_lock->unlock == NULL ||
       usb_lock->lock == NULL || usb_lock->unlock == NULL)
    {
        return false;
    }
    if(pci_lock->usr != usb_lock->usr)
    {
        return false;
    }
    union
    {
        void (*pci)(hs_common_pci_lock_t *);
        void (*usb)(hs_common_usb_lock_t *);
    } a, b;
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    a.pci = pci_lock->lock;
    b.usb = usb_lock->lock;
    if(memcmp(&a, &b, sizeof(a)) != 0)
    {
        return false;
    }
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    a.pci = pci_lock->unlock;
    b.usb = usb_lock->unlock;
    return memcmp(&a, &b, sizeof(a)) == 0;
}

static hs_common_pci_error_t hs_common_pci_xhci_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_bar_add(dev, 0, HS_COMMON_PCI_XHCI_BAR0_SIZE,
            HS_COMMON_PCI_BAR_F_64);
}

static bool hs_common_pci_xhci_ops_bar_access_valid(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    if(dev == NULL || dev->usr == NULL || bar != 0 ||
       offset >= HS_COMMON_PCI_XHCI_BAR0_SIZE ||
       (uint64_t)width > (uint64_t)HS_COMMON_PCI_XHCI_BAR0_SIZE - offset)
    {
        return false;
    }
    if(width != 1u && width != 2u && width != 4u)
    {
        return false;
    }
    if(!hs_common_pci_access_aligned(offset, width))
    {
        return false;
    }
    if(offset < 0x40u)
    {
        return offset + width <= 0x40u;
    }
    return width == 4u;
}

static uint64_t hs_common_pci_xhci_ops_bar_read(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_xhci_t *pdev = (hs_common_pci_xhci_t *)dev->usr;
    return hs_common_usb_xhci_mmio_read(&pdev->xhci, offset, width);
}

static void hs_common_pci_xhci_ops_bar_write(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_xhci_t *pdev = (hs_common_pci_xhci_t *)dev->usr;
    hs_common_usb_xhci_mmio_write(&pdev->xhci, offset, width, data);
}

static void hs_common_pci_xhci_ops_flush(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_xhci_t *pdev = (hs_common_pci_xhci_t *)dev->usr;
    if(pdev->flags.usb_irq_pending)
    {
        bool level = pdev->flags.usb_irq_level != 0;
        pdev->flags.usb_irq_pending = 0;
        (void)hs_common_pci_device_irq_set(&pdev->ep.dev, 0, level);
    }
}

static hs_common_pci_error_t hs_common_pci_xhci_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_xhci_t *pdev = (hs_common_pci_xhci_t *)dev->usr;
    hs_common_usb_error_t err = hs_common_usb_xhci_reset(&pdev->xhci);
    return err == HS_COMMON_USB_OK ? HS_COMMON_PCI_OK : HS_COMMON_PCI_ERR_STATE;
}

static hs_common_pci_error_t hs_common_pci_xhci_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_xhci_t *pdev = (hs_common_pci_xhci_t *)dev->usr;
    hs_common_usb_error_t err = hs_common_usb_xhci_loop(&pdev->xhci);
    return err == HS_COMMON_USB_OK ? HS_COMMON_PCI_OK : HS_COMMON_PCI_ERR_IO;
}

static const hs_common_pci_device_ops_t hs_common_pci_xhci_ops =
{
    hs_common_pci_xhci_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_xhci_ops_bar_read,
    hs_common_pci_xhci_ops_bar_write,
    hs_common_pci_xhci_ops_bar_access_valid,
    hs_common_pci_xhci_ops_reset,
    hs_common_pci_xhci_ops_loop,
    hs_common_pci_xhci_ops_flush
};

size_t hs_common_pci_xhci_get_size(void)
{
    return sizeof(hs_common_pci_xhci_t);
}

hs_common_pci_error_t hs_common_pci_xhci_init(hs_common_pci_xhci_t *dev,
        const hs_common_pci_xhci_config_t *cfg)
{
    if(dev == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(hs_common_pci_xhci_lock_same(&cfg->lock, &cfg->usb_lock))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->pci_mem = cfg->mem;
    hs_common_usb_xhci_config_t ucfg;
    memset(&ucfg, 0, sizeof(ucfg));
    ucfg.mem.read = hs_common_pci_xhci_mem_read;
    ucfg.mem.write = hs_common_pci_xhci_mem_write;
    ucfg.mem.usr = dev;
    ucfg.lock = cfg->usb_lock;
    ucfg.irq = hs_common_pci_xhci_irq_cb;
    ucfg.irq_usr = dev;
    ucfg.max_cmds_per_loop = cfg->max_cmds_per_loop;
    ucfg.max_trbs_per_loop = cfg->max_trbs_per_loop;
    ucfg.max_trbs_per_td = cfg->max_trbs_per_td;
    ucfg.uframes_per_loop = cfg->uframes_per_loop;
    hs_common_usb_error_t uerr = hs_common_usb_xhci_init(&dev->xhci, &ucfg);
    if(uerr != HS_COMMON_USB_OK)
    {
        memset(dev, 0, sizeof(*dev));
        return uerr == HS_COMMON_USB_ERR_INVALID_ARG ?
               HS_COMMON_PCI_ERR_INVALID_ARG : HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_xhci_ops;
    epcfg.usr = dev;
    epcfg.mem = cfg->mem;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = cfg->vendor_id ? cfg->vendor_id : HS_COMMON_PCI_XHCI_VENDOR_ID;
    epcfg.device_id = cfg->device_id ? cfg->device_id : HS_COMMON_PCI_XHCI_DEVICE_ID;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = cfg->revision ? cfg->revision : HS_COMMON_PCI_XHCI_REVISION;
    epcfg.class_code = 0x0cu;
    epcfg.subclass = 0x03u;
    epcfg.prog_if = 0x30u;
    epcfg.interrupt_pin = cfg->interrupt_pin ? cfg->interrupt_pin :
                          HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&dev->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_usb_xhci_deinit(&dev->xhci);
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    dev->flags.msi_enable = cfg->msi_enable ? 1u : 0u;
    dev->flags.msix_enable = cfg->msix_enable ? 1u : 0u;
    if(cfg->msi_enable)
    {
        hs_common_pci_msi_config_t mcfg;
        memset(&mcfg, 0, sizeof(mcfg));
        mcfg.vector_count = 1;
        mcfg.maskable = 1;
        err = hs_common_pci_msi_init(&dev->ep.dev, &mcfg, NULL);
    }
    if(err == HS_COMMON_PCI_OK && cfg->msix_enable)
    {
        hs_common_pci_msix_config_t xcfg;
        memset(&xcfg, 0, sizeof(xcfg));
        xcfg.entries = 1;
        xcfg.table_bar = 0;
        xcfg.table_offset = HS_COMMON_USB_XHCI_MSIX_TABLE_OFFSET;
        xcfg.pba_bar = 0;
        xcfg.pba_offset = HS_COMMON_USB_XHCI_MSIX_PBA_OFFSET;
        err = hs_common_pci_msix_init(&dev->ep.dev, &xcfg);
    }
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_pci_endpoint_deinit(&dev->ep);
        hs_common_usb_xhci_deinit(&dev->xhci);
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    dev->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_xhci_deinit(hs_common_pci_xhci_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->flags.initialized)
    {
        hs_common_pci_endpoint_deinit(&dev->ep);
        hs_common_usb_xhci_deinit(&dev->xhci);
    }
    memset(dev, 0, sizeof(*dev));
}

hs_common_pci_error_t hs_common_pci_xhci_loop(hs_common_pci_xhci_t *dev)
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

hs_common_pci_device_t *hs_common_pci_xhci_device_get(hs_common_pci_xhci_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ep.dev;
}

hs_common_usb_xhci_t *hs_common_pci_xhci_controller_get(hs_common_pci_xhci_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->xhci;
}

static void hs_common_pci_xhci_flush_irq(hs_common_pci_xhci_t *dev)
{
    if(dev != NULL && dev->flags.initialized && dev->flags.usb_irq_pending)
    {
        bool level = dev->flags.usb_irq_level != 0;
        dev->flags.usb_irq_pending = 0;
        (void)hs_common_pci_device_irq_set(&dev->ep.dev, 0, level);
    }
}

hs_common_usb_error_t hs_common_pci_xhci_usb_attach(hs_common_pci_xhci_t *dev,
        uint8_t port_index, hs_common_usb_device_t *usbdev)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    hs_common_usb_error_t err = hs_common_usb_xhci_usb_attach(&dev->xhci,
            port_index, usbdev);
    hs_common_pci_xhci_flush_irq(dev);
    return err;
}

hs_common_usb_error_t hs_common_pci_xhci_usb_detach(hs_common_pci_xhci_t *dev,
        uint8_t port_index)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    hs_common_usb_error_t err = hs_common_usb_xhci_usb_detach(&dev->xhci, port_index);
    hs_common_pci_xhci_flush_irq(dev);
    return err;
}
