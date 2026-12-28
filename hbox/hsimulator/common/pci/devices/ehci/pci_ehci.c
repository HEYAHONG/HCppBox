/***************************************************************
 * Name:      pci_ehci.c
 * Purpose:   实现EHCI PCI封装设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_ehci.h"
#include "../../pci_msi.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

#define HS_COMMON_PCI_EHCI_BAR0_SIZE HS_COMMON_USB_EHCI_BAR0_SIZE
#define HS_COMMON_PCI_EHCI_VENDOR_ID 0x8086u
#define HS_COMMON_PCI_EHCI_DEVICE_ID 0x24cdu
#define HS_COMMON_PCI_EHCI_REVISION 0x02u

static bool hs_common_pci_ehci_mem_read(void *usr, uint64_t addr, uint8_t *buf, size_t len)
{
    hs_common_pci_ehci_t *dev = (hs_common_pci_ehci_t *)usr;
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_pci_guest_mem_read(&dev->pci_mem, addr, buf, len) == HS_COMMON_PCI_OK;
}

static bool hs_common_pci_ehci_mem_write(void *usr, uint64_t addr, const uint8_t *buf, size_t len)
{
    hs_common_pci_ehci_t *dev = (hs_common_pci_ehci_t *)usr;
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_pci_guest_mem_write(&dev->pci_mem, addr, buf, len) == HS_COMMON_PCI_OK;
}

static void hs_common_pci_ehci_irq_cb(void *usr, bool level)
{
    hs_common_pci_ehci_t *dev = (hs_common_pci_ehci_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    dev->flags.usb_irq_pending = 1;
    dev->flags.usb_irq_level = level ? 1u : 0u;
}

static bool hs_common_pci_ehci_lock_same(const hs_common_pci_lock_t *pci_lock,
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

static hs_common_pci_error_t hs_common_pci_ehci_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_bar_add(dev, 0, HS_COMMON_PCI_EHCI_BAR0_SIZE, 0);
}

static bool hs_common_pci_ehci_ops_bar_access_valid(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    if(dev == NULL || dev->usr == NULL || bar != 0 ||
       offset >= HS_COMMON_PCI_EHCI_BAR0_SIZE ||
       (uint64_t)width > (uint64_t)HS_COMMON_PCI_EHCI_BAR0_SIZE - offset)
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
    if(offset < 0x10u)
    {
        return offset + width <= 0x10u;
    }
    return width == 4u;
}

static uint64_t hs_common_pci_ehci_ops_bar_read(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_ehci_t *pdev = (hs_common_pci_ehci_t *)dev->usr;
    return hs_common_usb_ehci_mmio_read(&pdev->ehci, offset, width);
}

static void hs_common_pci_ehci_ops_bar_write(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_ehci_t *pdev = (hs_common_pci_ehci_t *)dev->usr;
    hs_common_usb_ehci_mmio_write(&pdev->ehci, offset, width, data);
}

static void hs_common_pci_ehci_ops_flush(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_ehci_t *pdev = (hs_common_pci_ehci_t *)dev->usr;
    if(pdev->flags.usb_irq_pending)
    {
        bool level = pdev->flags.usb_irq_level != 0;
        pdev->flags.usb_irq_pending = 0;
        (void)hs_common_pci_device_irq_set(&pdev->ep.dev, 0, level);
    }
}

static hs_common_pci_error_t hs_common_pci_ehci_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_ehci_t *pdev = (hs_common_pci_ehci_t *)dev->usr;
    hs_common_usb_error_t err = hs_common_usb_ehci_reset(&pdev->ehci);
    return err == HS_COMMON_USB_OK ? HS_COMMON_PCI_OK : HS_COMMON_PCI_ERR_STATE;
}

static hs_common_pci_error_t hs_common_pci_ehci_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_ehci_t *pdev = (hs_common_pci_ehci_t *)dev->usr;
    hs_common_usb_error_t err = hs_common_usb_ehci_loop(&pdev->ehci);
    return err == HS_COMMON_USB_OK ? HS_COMMON_PCI_OK : HS_COMMON_PCI_ERR_IO;
}

static const hs_common_pci_device_ops_t hs_common_pci_ehci_ops =
{
    hs_common_pci_ehci_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_ehci_ops_bar_read,
    hs_common_pci_ehci_ops_bar_write,
    hs_common_pci_ehci_ops_bar_access_valid,
    hs_common_pci_ehci_ops_reset,
    hs_common_pci_ehci_ops_loop,
    hs_common_pci_ehci_ops_flush
};

size_t hs_common_pci_ehci_get_size(void)
{
    return sizeof(hs_common_pci_ehci_t);
}

hs_common_pci_error_t hs_common_pci_ehci_init(hs_common_pci_ehci_t *dev,
        const hs_common_pci_ehci_config_t *cfg)
{
    if(dev == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(hs_common_pci_ehci_lock_same(&cfg->lock, &cfg->usb_lock))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->pci_mem = cfg->mem;
    hs_common_usb_ehci_config_t ucfg;
    memset(&ucfg, 0, sizeof(ucfg));
    ucfg.mem.read = hs_common_pci_ehci_mem_read;
    ucfg.mem.write = hs_common_pci_ehci_mem_write;
    ucfg.mem.usr = dev;
    ucfg.lock = cfg->usb_lock;
    ucfg.irq = hs_common_pci_ehci_irq_cb;
    ucfg.irq_usr = dev;
    ucfg.max_qh_per_loop = cfg->max_qh_per_loop;
    ucfg.max_qtd_per_qh = cfg->max_qtd_per_qh;
    ucfg.uframes_per_loop = cfg->uframes_per_loop;
    hs_common_usb_error_t uerr = hs_common_usb_ehci_init(&dev->ehci, &ucfg);
    if(uerr != HS_COMMON_USB_OK)
    {
        memset(dev, 0, sizeof(*dev));
        return uerr == HS_COMMON_USB_ERR_INVALID_ARG ?
               HS_COMMON_PCI_ERR_INVALID_ARG : HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_ehci_ops;
    epcfg.usr = dev;
    epcfg.mem = cfg->mem;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = cfg->vendor_id ? cfg->vendor_id : HS_COMMON_PCI_EHCI_VENDOR_ID;
    epcfg.device_id = cfg->device_id ? cfg->device_id : HS_COMMON_PCI_EHCI_DEVICE_ID;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = cfg->revision ? cfg->revision : HS_COMMON_PCI_EHCI_REVISION;
    epcfg.class_code = 0x0cu;
    epcfg.subclass = 0x03u;
    epcfg.prog_if = 0x20u;
    epcfg.interrupt_pin = cfg->interrupt_pin ? cfg->interrupt_pin :
                          HS_COMMON_PCI_INTERRUPT_PIN_INTD;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&dev->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_usb_ehci_deinit(&dev->ehci);
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    dev->flags.msi_enable = cfg->msi_enable ? 1u : 0u;
    if(cfg->msi_enable)
    {
        hs_common_pci_msi_config_t mcfg;
        memset(&mcfg, 0, sizeof(mcfg));
        mcfg.vector_count = 1;
        mcfg.maskable = 1;
        err = hs_common_pci_msi_init(&dev->ep.dev, &mcfg, NULL);
        if(err != HS_COMMON_PCI_OK)
        {
            hs_common_pci_endpoint_deinit(&dev->ep);
            hs_common_usb_ehci_deinit(&dev->ehci);
            memset(dev, 0, sizeof(*dev));
            return err;
        }
    }
    dev->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_ehci_deinit(hs_common_pci_ehci_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->flags.initialized)
    {
        hs_common_pci_endpoint_deinit(&dev->ep);
        hs_common_usb_ehci_deinit(&dev->ehci);
    }
    memset(dev, 0, sizeof(*dev));
}

hs_common_pci_error_t hs_common_pci_ehci_loop(hs_common_pci_ehci_t *dev)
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

hs_common_pci_device_t *hs_common_pci_ehci_device_get(hs_common_pci_ehci_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ep.dev;
}

hs_common_usb_ehci_t *hs_common_pci_ehci_controller_get(hs_common_pci_ehci_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ehci;
}

static void hs_common_pci_ehci_flush_irq(hs_common_pci_ehci_t *dev)
{
    if(dev != NULL && dev->flags.initialized && dev->flags.usb_irq_pending)
    {
        bool level = dev->flags.usb_irq_level != 0;
        dev->flags.usb_irq_pending = 0;
        (void)hs_common_pci_device_irq_set(&dev->ep.dev, 0, level);
    }
}

hs_common_usb_error_t hs_common_pci_ehci_usb_attach(hs_common_pci_ehci_t *dev,
        uint8_t port_index, hs_common_usb_device_t *usbdev)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    hs_common_usb_error_t err = hs_common_usb_ehci_usb_attach(&dev->ehci,
            port_index, usbdev);
    hs_common_pci_ehci_flush_irq(dev);
    return err;
}

hs_common_usb_error_t hs_common_pci_ehci_usb_detach(hs_common_pci_ehci_t *dev,
        uint8_t port_index)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    hs_common_usb_error_t err = hs_common_usb_ehci_usb_detach(&dev->ehci, port_index);
    hs_common_pci_ehci_flush_irq(dev);
    return err;
}
