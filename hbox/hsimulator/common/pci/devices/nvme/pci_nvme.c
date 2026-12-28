/***************************************************************
 * Name:      pci_nvme.c
 * Purpose:   实现NVMe PCIe控制器设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_nvme.h"
#include "pci_nvme_internal.h"
#include "../../pci_msi.h"
#include "../../pci_msix.h"
#include "../../pci_pcie.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

static uint32_t hs_common_pci_nvme_cap_lo(void)
{
    return (HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MAX - 1u) |
           HS_COMMON_PCI_NVME_CAP_CQR |
           (HS_COMMON_PCI_NVME_CAP_TO_DEFAULT << HS_COMMON_PCI_NVME_CAP_TO_SHIFT);
}

static void hs_common_pci_nvme_copy_string(char *dst, size_t dst_size, const char *src)
{
    memset(dst, 0, dst_size);
    if(src != NULL && dst_size > 0)
    {
        size_t n = strlen(src);
        if(n >= dst_size)
        {
            n = dst_size - 1u;
        }
        memcpy(dst, src, n);
    }
}

void hs_common_pci_nvme_controller_reset_locked(hs_common_pci_nvme_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < 32u; i++)
    {
        if((dev->vector_asserted & (1u << i)) != 0)
        {
            (void)hs_common_pci_irq_set_locked(&dev->ep.dev, i, false);
        }
    }
    dev->vector_asserted = 0;
    dev->vector_pending = 0;
    dev->irq_mask = 0;
    dev->cc = 0;
    dev->aqa = 0;
    dev->asq = 0;
    dev->acq = 0;
    dev->vwc_enable = 0;
    dev->flags.rdy = 0;
    dev->flags.cfs = 0;
    dev->flags.shutdown = 0;
    dev->shst = 0;
    for(uint32_t i = 0; i <= HS_COMMON_PCI_NVME_IO_QUEUES_MAX; i++)
    {
        hs_common_pci_nvme_queue_clear_locked(dev, (uint8_t)i, false);
        hs_common_pci_nvme_queue_clear_locked(dev, (uint8_t)i, true);
    }
}

static void hs_common_pci_nvme_cc_write_locked(hs_common_pci_nvme_t *dev, uint32_t data)
{
    uint32_t new_cc = data & HS_COMMON_PCI_NVME_CC_WMASK;
    uint32_t old_cc = dev->cc;
    if((new_cc & HS_COMMON_PCI_NVME_CC_EN) == 0)
    {
        hs_common_pci_nvme_controller_reset_locked(dev);
        return;
    }
    if((old_cc & HS_COMMON_PCI_NVME_CC_EN) == 0)
    {
        bool ok = true;
        if((new_cc & HS_COMMON_PCI_NVME_CC_CSS_MASK) != 0 ||
           (new_cc & HS_COMMON_PCI_NVME_CC_MPS_MASK) != 0 ||
           (new_cc & HS_COMMON_PCI_NVME_CC_AMS_MASK) != 0 ||
           ((new_cc & HS_COMMON_PCI_NVME_CC_IOSQES_MASK) >>
            HS_COMMON_PCI_NVME_CC_IOSQES_SHIFT) != HS_COMMON_PCI_NVME_CC_IOSQES_VALUE ||
           ((new_cc & HS_COMMON_PCI_NVME_CC_IOCQES_MASK) >>
            HS_COMMON_PCI_NVME_CC_IOCQES_SHIFT) != HS_COMMON_PCI_NVME_CC_IOCQES_VALUE ||
           (new_cc & HS_COMMON_PCI_NVME_CC_SHN_MASK) != 0)
        {
            ok = false;
        }
        uint32_t asqs = dev->aqa & HS_COMMON_PCI_NVME_AQA_ASQS_MASK;
        uint32_t acqs = (dev->aqa & HS_COMMON_PCI_NVME_AQA_ACQS_MASK) >>
                        HS_COMMON_PCI_NVME_AQA_ACQS_SHIFT;
        uint32_t sq_size = asqs + 1u;
        uint32_t cq_size = acqs + 1u;
        if(sq_size < HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MIN ||
           sq_size > HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MAX ||
           cq_size < HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MIN ||
           cq_size > HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MAX ||
           dev->asq == 0 || dev->acq == 0)
        {
            ok = false;
        }
        if(!ok)
        {
            dev->flags.cfs = 1;
            dev->flags.rdy = 0;
            dev->cc = 0;
            return;
        }
        dev->cc = new_cc;
        dev->flags.rdy = 1;
        dev->flags.cfs = 0;
        dev->flags.shutdown = 0;
        dev->shst = 0;
        for(uint32_t i = 0; i <= HS_COMMON_PCI_NVME_IO_QUEUES_MAX; i++)
        {
            hs_common_pci_nvme_queue_clear_locked(dev, (uint8_t)i, false);
            hs_common_pci_nvme_queue_clear_locked(dev, (uint8_t)i, true);
        }
        hs_common_pci_nvme_queue_setup_locked(dev, 0, false, dev->asq,
                (uint16_t)sq_size, 0, 0, false);
        hs_common_pci_nvme_queue_setup_locked(dev, 0, true, dev->acq,
                (uint16_t)cq_size, 0, 0, true);
        dev->vector_pending = 0;
        dev->vector_asserted = 0;
        dev->irq_mask = 0;
    }
    else
    {
        uint32_t shn = new_cc & HS_COMMON_PCI_NVME_CC_SHN_MASK;
        if(shn == 0x0000c000u)
        {
            return;
        }
        dev->cc = (old_cc & ~HS_COMMON_PCI_NVME_CC_SHN_MASK) | shn;
        if(shn != 0)
        {
            dev->flags.shutdown = 1;
            dev->shst = HS_COMMON_PCI_NVME_CSTS_SHST_COMPLETE;
        }
        else
        {
            dev->flags.shutdown = 0;
            dev->shst = 0;
        }
    }
}

static hs_common_pci_error_t hs_common_pci_nvme_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_bar_add(dev, 0, HS_COMMON_PCI_NVME_BAR0_SIZE,
            HS_COMMON_PCI_BAR_F_64);
}

static bool hs_common_pci_nvme_ops_bar_access_valid(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    (void)dev;
    if(bar != 0 || offset >= HS_COMMON_PCI_NVME_BAR0_SIZE ||
       (uint64_t)width > (uint64_t)HS_COMMON_PCI_NVME_BAR0_SIZE - offset)
    {
        return false;
    }
    if(width == 4u)
    {
        return true;
    }
    if(width == 8u)
    {
        return offset == HS_COMMON_PCI_NVME_REG_CAP ||
               offset == HS_COMMON_PCI_NVME_REG_ASQ ||
               offset == HS_COMMON_PCI_NVME_REG_ACQ;
    }
    return false;
}

static uint64_t hs_common_pci_nvme_ops_bar_read(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_nvme_t *nvme = (hs_common_pci_nvme_t *)dev->usr;
    uint64_t db_end = HS_COMMON_PCI_NVME_DOORBELL_BASE +
                      (uint64_t)(nvme->io_queues + 1u) * 8u;
    if(offset >= HS_COMMON_PCI_NVME_DOORBELL_BASE && offset < db_end)
    {
        return 0;
    }
    if(width == 8u)
    {
        if(offset == HS_COMMON_PCI_NVME_REG_CAP)
        {
            return (uint64_t)hs_common_pci_nvme_cap_lo() |
                   ((uint64_t)HS_COMMON_PCI_NVME_CAP2_DEFAULT << 32);
        }
        if(offset == HS_COMMON_PCI_NVME_REG_ASQ)
        {
            return nvme->asq;
        }
        if(offset == HS_COMMON_PCI_NVME_REG_ACQ)
        {
            return nvme->acq;
        }
        return 0;
    }
    switch(offset)
    {
    case HS_COMMON_PCI_NVME_REG_CAP:
        return hs_common_pci_nvme_cap_lo();
    case HS_COMMON_PCI_NVME_REG_CAP + 4u:
        return HS_COMMON_PCI_NVME_CAP2_DEFAULT;
    case HS_COMMON_PCI_NVME_REG_VS:
        return HS_COMMON_PCI_NVME_VERSION;
    case HS_COMMON_PCI_NVME_REG_INTMS:
    case HS_COMMON_PCI_NVME_REG_INTMC:
        return nvme->irq_mask;
    case HS_COMMON_PCI_NVME_REG_CC:
        return nvme->cc;
    case HS_COMMON_PCI_NVME_REG_CSTS:
        return (nvme->flags.rdy ? HS_COMMON_PCI_NVME_CSTS_RDY : 0u) |
               (nvme->flags.cfs ? HS_COMMON_PCI_NVME_CSTS_CFS : 0u) |
               (((uint32_t)nvme->shst << HS_COMMON_PCI_NVME_CSTS_SHST_SHIFT) &
                HS_COMMON_PCI_NVME_CSTS_SHST_MASK);
    case HS_COMMON_PCI_NVME_REG_AQA:
        return nvme->aqa;
    case HS_COMMON_PCI_NVME_REG_ASQ:
        return (uint32_t)(nvme->asq & 0xffffffffu);
    case HS_COMMON_PCI_NVME_REG_ASQ + 4u:
        return (uint32_t)(nvme->asq >> 32);
    case HS_COMMON_PCI_NVME_REG_ACQ:
        return (uint32_t)(nvme->acq & 0xffffffffu);
    case HS_COMMON_PCI_NVME_REG_ACQ + 4u:
        return (uint32_t)(nvme->acq >> 32);
    default:
        return 0;
    }
}

static void hs_common_pci_nvme_ops_bar_write(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_nvme_t *nvme = (hs_common_pci_nvme_t *)dev->usr;
    if(width == 8u)
    {
        if(offset == HS_COMMON_PCI_NVME_REG_ASQ)
        {
            nvme->asq = data & ~0xfffull;
        }
        else if(offset == HS_COMMON_PCI_NVME_REG_ACQ)
        {
            nvme->acq = data & ~0xfffull;
        }
        return;
    }
    uint64_t db_end = HS_COMMON_PCI_NVME_DOORBELL_BASE +
                      (uint64_t)(nvme->io_queues + 1u) * 8u;
    if(offset >= HS_COMMON_PCI_NVME_DOORBELL_BASE && offset < db_end)
    {
        uint32_t index = (uint32_t)((offset - HS_COMMON_PCI_NVME_DOORBELL_BASE) / 4u);
        hs_common_pci_nvme_doorbell_write_locked(nvme, index, (uint32_t)data);
        return;
    }
    switch(offset)
    {
    case HS_COMMON_PCI_NVME_REG_INTMS:
        nvme->irq_mask |= (uint32_t)data;
        hs_common_pci_nvme_irq_update_all_locked(nvme);
        break;
    case HS_COMMON_PCI_NVME_REG_INTMC:
        nvme->irq_mask &= ~(uint32_t)data;
        hs_common_pci_nvme_irq_update_all_locked(nvme);
        break;
    case HS_COMMON_PCI_NVME_REG_CC:
        hs_common_pci_nvme_cc_write_locked(nvme, (uint32_t)data);
        break;
    case HS_COMMON_PCI_NVME_REG_AQA:
        nvme->aqa = (uint32_t)data & 0x0fff0fffu;
        break;
    case HS_COMMON_PCI_NVME_REG_ASQ:
        nvme->asq = (nvme->asq & 0xffffffff00000000ull) |
                    ((uint64_t)data & ~0xfffull);
        break;
    case HS_COMMON_PCI_NVME_REG_ASQ + 4u:
        nvme->asq = (nvme->asq & 0xffffffffull) | ((uint64_t)data << 32);
        break;
    case HS_COMMON_PCI_NVME_REG_ACQ:
        nvme->acq = (nvme->acq & 0xffffffff00000000ull) |
                    ((uint64_t)data & ~0xfffull);
        break;
    case HS_COMMON_PCI_NVME_REG_ACQ + 4u:
        nvme->acq = (nvme->acq & 0xffffffffull) | ((uint64_t)data << 32);
        break;
    default:
        break;
    }
}

static hs_common_pci_error_t hs_common_pci_nvme_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_nvme_controller_reset_locked((hs_common_pci_nvme_t *)dev->usr);
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_nvme_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return HS_COMMON_PCI_OK;
}

static void hs_common_pci_nvme_config_write(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t data)
{
    (void)data;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_nvme_t *nvme = (hs_common_pci_nvme_t *)dev->usr;
    uint32_t end = offset + width;
    if(nvme->ep.dev.caps.msix_offset != 0 &&
       offset < (uint32_t)nvme->ep.dev.caps.msix_offset + 4u &&
       end > (uint32_t)nvme->ep.dev.caps.msix_offset + 2u)
    {
        hs_common_pci_nvme_irq_update_all_locked(nvme);
    }
    if(nvme->ep.dev.caps.msi_offset != 0 &&
       offset < (uint32_t)nvme->ep.dev.caps.msi_offset + 4u &&
       end > (uint32_t)nvme->ep.dev.caps.msi_offset + 2u)
    {
        hs_common_pci_nvme_irq_update_all_locked(nvme);
    }
}

static const hs_common_pci_device_ops_t hs_common_pci_nvme_ops =
{
    hs_common_pci_nvme_ops_init,
    NULL,
    NULL,
    hs_common_pci_nvme_config_write,
    hs_common_pci_nvme_ops_bar_read,
    hs_common_pci_nvme_ops_bar_write,
    hs_common_pci_nvme_ops_bar_access_valid,
    hs_common_pci_nvme_ops_reset,
    hs_common_pci_nvme_ops_loop,
    NULL
};

size_t hs_common_pci_nvme_get_size(void)
{
    return sizeof(hs_common_pci_nvme_t);
}

hs_common_pci_error_t hs_common_pci_nvme_init(hs_common_pci_nvme_t *dev,
        const hs_common_pci_nvme_config_t *cfg)
{
    if(dev == NULL || cfg == NULL || cfg->backend == NULL ||
       cfg->backend->read == NULL || cfg->backend->write == NULL ||
       cfg->backend->block_count == 0)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    uint8_t io_queues = cfg->io_queues;
    if(io_queues == 0)
    {
        io_queues = HS_COMMON_PCI_NVME_IO_QUEUES_MAX;
    }
    if(io_queues > HS_COMMON_PCI_NVME_IO_QUEUES_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    uint8_t msix_entries = cfg->msix_entries;
    if(msix_entries == 0)
    {
        msix_entries = HS_COMMON_PCI_NVME_MSIX_ENTRIES_DEFAULT;
    }
    if(msix_entries > HS_COMMON_PCI_NVME_MSIX_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = *cfg->backend;
    dev->io_queues = io_queues;
    dev->msix_entries = msix_entries;
    hs_common_pci_nvme_copy_string(dev->serial, sizeof(dev->serial),
            (cfg->serial != NULL) ? cfg->serial : "HBOXNVME0001");
    hs_common_pci_nvme_copy_string(dev->model, sizeof(dev->model),
            (cfg->model != NULL) ? cfg->model : "HBox NVMe Controller");
    hs_common_pci_nvme_copy_string(dev->firmware, sizeof(dev->firmware),
            (cfg->firmware != NULL) ? cfg->firmware : "1.0");
    hs_common_pci_nvme_copy_string(dev->nqn, sizeof(dev->nqn),
            (cfg->nqn != NULL) ? cfg->nqn : "nqn.2026-12.hbox:nvme:1");
    hs_common_pci_pcie_config_t pcfg;
    memset(&pcfg, 0, sizeof(pcfg));
    if(cfg->pcie_cfg != NULL)
    {
        pcfg = *cfg->pcie_cfg;
    }
    else
    {
        pcfg.port_type = HS_COMMON_PCI_PCIE_TYPE_ENDPOINT;
        pcfg.link_cap = 3u | (4u << 4);
        pcfg.link_status = (uint16_t)(3u | (4u << 4) |
                HS_COMMON_PCI_PCIE_LNKSTA_DLL_ACTIVE);
    }
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_nvme_ops;
    epcfg.usr = dev;
    epcfg.mem = cfg->mem;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_EXP_SIZE;
    epcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_NVME_VENDOR_ID : cfg->vendor_id;
    epcfg.device_id = (cfg->device_id == 0) ? HS_COMMON_PCI_NVME_DEVICE_ID : cfg->device_id;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = (cfg->revision == 0) ? HS_COMMON_PCI_NVME_REVISION : cfg->revision;
    epcfg.prog_if = 0x02;
    epcfg.subclass = 0x08;
    epcfg.class_code = 0x01;
    epcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    epcfg.pcie = 1;
    epcfg.pcie_cfg = &pcfg;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&dev->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        memset(dev, 0, sizeof(*dev));
        return err;
    }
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
            memset(dev, 0, sizeof(*dev));
            return err;
        }
        dev->flags.msi_enable = 1;
    }
    if(cfg->msix_enable)
    {
        hs_common_pci_msix_config_t mcfgx;
        memset(&mcfgx, 0, sizeof(mcfgx));
        mcfgx.entries = dev->msix_entries;
        mcfgx.table_bar = 0;
        mcfgx.table_offset = HS_COMMON_PCI_NVME_MSIX_TABLE_OFFSET;
        mcfgx.pba_bar = 0;
        mcfgx.pba_offset = HS_COMMON_PCI_NVME_MSIX_PBA_OFFSET;
        err = hs_common_pci_msix_init(&dev->ep.dev, &mcfgx);
        if(err != HS_COMMON_PCI_OK)
        {
            hs_common_pci_endpoint_deinit(&dev->ep);
            memset(dev, 0, sizeof(*dev));
            return err;
        }
        dev->flags.msix_enable = 1;
    }
    dev->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_nvme_deinit(hs_common_pci_nvme_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->flags.initialized)
    {
        hs_common_pci_endpoint_deinit(&dev->ep);
    }
    memset(dev, 0, sizeof(*dev));
}

hs_common_pci_error_t hs_common_pci_nvme_loop(hs_common_pci_nvme_t *dev)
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

hs_common_pci_device_t *hs_common_pci_nvme_device_get(hs_common_pci_nvme_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ep.dev;
}
