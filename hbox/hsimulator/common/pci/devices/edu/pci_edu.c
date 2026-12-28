/***************************************************************
 * Name:      pci_edu.c
 * Purpose:   实现QEMU EDU设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_edu.h"
#include "../../pci_msi.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

static bool hs_common_pci_edu_access_valid(uint64_t offset, uint8_t width)
{
    if(offset >= HS_COMMON_PCI_EDU_BAR0_SIZE || width == 0 ||
       (uint64_t)width > HS_COMMON_PCI_EDU_BAR0_SIZE - offset)
    {
        return false;
    }
    if(offset < 0x80u)
    {
        return width == 4u;
    }
    if(offset >= 0x80u && offset < 0xa0u)
    {
        return width == 4u || width == 8u;
    }
    if(offset >= HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET &&
       offset < HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET + HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE)
    {
        return hs_common_pci_mmio_width_valid(width) &&
               (uint64_t)width <= (HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET +
                                   HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE) - offset;
    }
    return width == 4u || width == 8u;
}

static void hs_common_pci_edu_raise_irq_locked(hs_common_pci_edu_t *edu, uint32_t bits)
{
    edu->irq_status |= bits;
    if(edu->irq_status != 0)
    {
        (void)hs_common_pci_irq_set_locked(&edu->ep.dev, 0, true);
    }
}

static void hs_common_pci_edu_lower_irq_locked(hs_common_pci_edu_t *edu, uint32_t bits)
{
    edu->irq_status &= ~bits;
    if(edu->irq_status == 0)
    {
        (void)hs_common_pci_irq_set_locked(&edu->ep.dev, 0, false);
    }
}

static uint64_t hs_common_pci_edu_dma_get(const hs_common_pci_edu_t *edu, uint32_t offset)
{
    switch(offset)
    {
    case HS_COMMON_PCI_EDU_REG_DMA_SRC:
        return edu->dma.src;
    case HS_COMMON_PCI_EDU_REG_DMA_DST:
        return edu->dma.dst;
    case HS_COMMON_PCI_EDU_REG_DMA_CNT:
        return edu->dma.cnt;
    case HS_COMMON_PCI_EDU_REG_DMA_CMD:
        return edu->dma.cmd;
    default:
        return ~0ull;
    }
}

static void hs_common_pci_edu_dma_set_locked(hs_common_pci_edu_t *edu, uint32_t offset, uint64_t value)
{
    if((edu->dma.cmd & HS_COMMON_PCI_EDU_DMA_CMD_RUN) != 0)
    {
        return;
    }
    switch(offset)
    {
    case HS_COMMON_PCI_EDU_REG_DMA_SRC:
        edu->dma.src = value;
        break;
    case HS_COMMON_PCI_EDU_REG_DMA_DST:
        edu->dma.dst = value;
        break;
    case HS_COMMON_PCI_EDU_REG_DMA_CNT:
        edu->dma.cnt = value;
        break;
    case HS_COMMON_PCI_EDU_REG_DMA_CMD:
        if((value & HS_COMMON_PCI_EDU_DMA_CMD_RUN) != 0)
        {
            edu->dma.cmd = value & (HS_COMMON_PCI_EDU_DMA_CMD_RUN |
                                    HS_COMMON_PCI_EDU_DMA_CMD_DIR |
                                    HS_COMMON_PCI_EDU_DMA_CMD_IRQ);
        }
        break;
    default:
        break;
    }
}

static uint32_t hs_common_pci_edu_read32_locked(hs_common_pci_edu_t *edu, uint32_t offset)
{
    switch(offset)
    {
    case HS_COMMON_PCI_EDU_REG_ID:
        return HS_COMMON_PCI_EDU_ID_VALUE;
    case HS_COMMON_PCI_EDU_REG_ADDR4:
        return edu->addr4;
    case HS_COMMON_PCI_EDU_REG_FACT:
        return edu->fact;
    case HS_COMMON_PCI_EDU_REG_STATUS:
        return edu->status;
    case HS_COMMON_PCI_EDU_REG_IRQ_STATUS:
        return edu->irq_status;
    case HS_COMMON_PCI_EDU_REG_DMA_SRC:
    case HS_COMMON_PCI_EDU_REG_DMA_DST:
    case HS_COMMON_PCI_EDU_REG_DMA_CNT:
    case HS_COMMON_PCI_EDU_REG_DMA_CMD:
        return (uint32_t)(hs_common_pci_edu_dma_get(edu, offset) & 0xffffffffu);
    case HS_COMMON_PCI_EDU_REG_DMA_SRC + 4u:
    case HS_COMMON_PCI_EDU_REG_DMA_DST + 4u:
    case HS_COMMON_PCI_EDU_REG_DMA_CNT + 4u:
    case HS_COMMON_PCI_EDU_REG_DMA_CMD + 4u:
        return (uint32_t)(hs_common_pci_edu_dma_get(edu, offset - 4u) >> 32);
    default:
        return 0xffffffffu;
    }
}

static void hs_common_pci_edu_write32_locked(hs_common_pci_edu_t *edu, uint32_t offset, uint32_t value)
{
    switch(offset)
    {
    case HS_COMMON_PCI_EDU_REG_ADDR4:
        edu->addr4 = ~value;
        break;
    case HS_COMMON_PCI_EDU_REG_FACT:
        if((edu->status & HS_COMMON_PCI_EDU_STATUS_COMPUTING) == 0)
        {
            edu->fact = value;
            edu->fact_acc = 1;
            edu->fact_remaining = value;
            edu->status |= HS_COMMON_PCI_EDU_STATUS_COMPUTING;
        }
        break;
    case HS_COMMON_PCI_EDU_REG_STATUS:
        edu->status = (edu->status & ~HS_COMMON_PCI_EDU_STATUS_IRQFACT) |
                      (value & HS_COMMON_PCI_EDU_STATUS_IRQFACT);
        break;
    case HS_COMMON_PCI_EDU_REG_IRQ_RAISE:
        if(value != 0)
        {
            hs_common_pci_edu_raise_irq_locked(edu, value);
        }
        break;
    case HS_COMMON_PCI_EDU_REG_IRQ_ACK:
        hs_common_pci_edu_lower_irq_locked(edu, value);
        break;
    case HS_COMMON_PCI_EDU_REG_DMA_SRC:
    case HS_COMMON_PCI_EDU_REG_DMA_DST:
    case HS_COMMON_PCI_EDU_REG_DMA_CNT:
    case HS_COMMON_PCI_EDU_REG_DMA_CMD:
    {
        uint64_t old = hs_common_pci_edu_dma_get(edu, offset);
        uint64_t nv = (old & 0xffffffff00000000ull) | (uint64_t)value;
        hs_common_pci_edu_dma_set_locked(edu, offset, nv);
    }
    break;
    case HS_COMMON_PCI_EDU_REG_DMA_SRC + 4u:
    case HS_COMMON_PCI_EDU_REG_DMA_DST + 4u:
    case HS_COMMON_PCI_EDU_REG_DMA_CNT + 4u:
    case HS_COMMON_PCI_EDU_REG_DMA_CMD + 4u:
        if((edu->dma.cmd & HS_COMMON_PCI_EDU_DMA_CMD_RUN) == 0)
        {
            uint32_t base = offset - 4u;
            uint64_t old = hs_common_pci_edu_dma_get(edu, base);
            uint64_t nv = (old & 0xffffffffull) | ((uint64_t)value << 32);
            hs_common_pci_edu_dma_set_locked(edu, base, nv);
        }
        break;
    default:
        break;
    }
}

static hs_common_pci_error_t hs_common_pci_edu_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_bar_add(dev, 0, HS_COMMON_PCI_EDU_BAR0_SIZE, 0);
}

static bool hs_common_pci_edu_ops_bar_access_valid(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    (void)dev;
    return (bar == 0) && hs_common_pci_edu_access_valid(offset, width);
}

static uint64_t hs_common_pci_edu_ops_bar_read(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return ~0ull;
    }
    hs_common_pci_edu_t *edu = (hs_common_pci_edu_t *)dev->usr;
    if(offset >= HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET &&
       offset < HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET + HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE)
    {
        uint64_t buf_off = offset - HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET;
        uint64_t value = 0;
        for(uint8_t i = 0; i < width; i++)
        {
            value |= ((uint64_t)edu->dma_buf[buf_off + i]) << (i * 8u);
        }
        return value;
    }
    if(width == 8u)
    {
        uint32_t lo = hs_common_pci_edu_read32_locked(edu, (uint32_t)offset);
        uint32_t hi = hs_common_pci_edu_read32_locked(edu, (uint32_t)offset + 4u);
        return (uint64_t)lo | ((uint64_t)hi << 32);
    }
    return hs_common_pci_edu_read32_locked(edu, (uint32_t)offset);
}

static void hs_common_pci_edu_ops_bar_write(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_edu_t *edu = (hs_common_pci_edu_t *)dev->usr;
    if(offset >= HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET &&
       offset < HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET + HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE)
    {
        uint64_t buf_off = offset - HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET;
        for(uint8_t i = 0; i < width; i++)
        {
            edu->dma_buf[buf_off + i] = (uint8_t)((data >> (i * 8u)) & 0xffu);
        }
        return;
    }
    if(width == 8u)
    {
        hs_common_pci_edu_write32_locked(edu, (uint32_t)offset, (uint32_t)(data & 0xffffffffu));
        hs_common_pci_edu_write32_locked(edu, (uint32_t)offset + 4u, (uint32_t)(data >> 32));
        return;
    }
    hs_common_pci_edu_write32_locked(edu, (uint32_t)offset, (uint32_t)data);
}

static hs_common_pci_error_t hs_common_pci_edu_ops_reset(hs_common_pci_device_t *dev, bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_edu_t *edu = (hs_common_pci_edu_t *)dev->usr;
    edu->addr4 = 0;
    edu->fact = 0;
    edu->fact_acc = 0;
    edu->fact_remaining = 0;
    edu->status = 0;
    edu->irq_status = 0;
    memset(&edu->dma, 0, sizeof(edu->dma));
    memset(edu->dma_buf, 0, sizeof(edu->dma_buf));
    return HS_COMMON_PCI_OK;
}

static void hs_common_pci_edu_process_fact_locked(hs_common_pci_edu_t *edu)
{
    if((edu->status & HS_COMMON_PCI_EDU_STATUS_COMPUTING) == 0)
    {
        return;
    }
    uint32_t steps = edu->fact_steps;
    while(steps > 0 && edu->fact_remaining > 0)
    {
        edu->fact_acc *= edu->fact_remaining;
        edu->fact_remaining--;
        steps--;
    }
    if(edu->fact_remaining == 0)
    {
        edu->fact = edu->fact_acc;
        edu->status &= ~HS_COMMON_PCI_EDU_STATUS_COMPUTING;
        if((edu->status & HS_COMMON_PCI_EDU_STATUS_IRQFACT) != 0)
        {
            hs_common_pci_edu_raise_irq_locked(edu, HS_COMMON_PCI_EDU_IRQ_FACT);
        }
    }
}

static void hs_common_pci_edu_process_dma_locked(hs_common_pci_edu_t *edu)
{
    if((edu->dma.cmd & HS_COMMON_PCI_EDU_DMA_CMD_RUN) == 0)
    {
        return;
    }
    uint64_t cmd = edu->dma.cmd;
    uint64_t cnt = edu->dma.cnt;
    bool dir_to_guest = (cmd & HS_COMMON_PCI_EDU_DMA_CMD_DIR) != 0;
    bool valid = false;
    uint64_t guest_addr = dir_to_guest ? edu->dma.dst : edu->dma.src;
    uint64_t dev_addr = dir_to_guest ? edu->dma.src : edu->dma.dst;
    if(cnt <= HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE)
    {
        if(dev_addr >= HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET &&
           dev_addr <= HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET + HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE &&
           cnt <= (uint64_t)(HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET + HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE) - dev_addr)
        {
            valid = true;
        }
    }
    if(valid)
    {
        uint64_t buf_off = dev_addr - HS_COMMON_PCI_EDU_DMA_BUFFER_OFFSET;
        uint64_t addr = guest_addr & edu->dma_mask;
        hs_common_pci_error_t err;
        if(dir_to_guest)
        {
            err = hs_common_pci_guest_mem_write(&edu->ep.dev.mem, addr,
                    edu->dma_buf + buf_off, (size_t)cnt);
        }
        else
        {
            err = hs_common_pci_guest_mem_read(&edu->ep.dev.mem, addr,
                    edu->dma_buf + buf_off, (size_t)cnt);
        }
        (void)err;
    }
    edu->dma.cmd &= ~HS_COMMON_PCI_EDU_DMA_CMD_RUN;
    if((cmd & HS_COMMON_PCI_EDU_DMA_CMD_IRQ) != 0)
    {
        hs_common_pci_edu_raise_irq_locked(edu, HS_COMMON_PCI_EDU_IRQ_DMA);
    }
}

static hs_common_pci_error_t hs_common_pci_edu_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_edu_t *edu = (hs_common_pci_edu_t *)dev->usr;
    hs_common_pci_edu_process_fact_locked(edu);
    hs_common_pci_edu_process_dma_locked(edu);
    return HS_COMMON_PCI_OK;
}

static const hs_common_pci_device_ops_t hs_common_pci_edu_ops =
{
    hs_common_pci_edu_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_edu_ops_bar_read,
    hs_common_pci_edu_ops_bar_write,
    hs_common_pci_edu_ops_bar_access_valid,
    hs_common_pci_edu_ops_reset,
    hs_common_pci_edu_ops_loop,
    NULL
};

size_t hs_common_pci_edu_get_size(void)
{
    return sizeof(hs_common_pci_edu_t);
}

hs_common_pci_error_t hs_common_pci_edu_init(hs_common_pci_edu_t *edu,
        const hs_common_pci_edu_config_t *cfg)
{
    if(edu == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(edu, 0, sizeof(*edu));
    edu->dma_mask = (cfg->dma_mask == 0) ? HS_COMMON_PCI_EDU_DMA_MASK_DEFAULT : cfg->dma_mask;
    edu->fact_steps = (cfg->fact_steps == 0) ? HS_COMMON_PCI_EDU_FACT_STEPS_DEFAULT : cfg->fact_steps;
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_edu_ops;
    epcfg.usr = edu;
    epcfg.mem = cfg->mem;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_EDU_VENDOR_ID : cfg->vendor_id;
    epcfg.device_id = (cfg->device_id == 0) ? HS_COMMON_PCI_EDU_DEVICE_ID : cfg->device_id;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = (cfg->revision == 0) ? HS_COMMON_PCI_EDU_REVISION : cfg->revision;
    epcfg.prog_if = 0;
    epcfg.subclass = 0;
    epcfg.class_code = 0xff;
    epcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    epcfg.pcie = 0;
    epcfg.pcie_cfg = NULL;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&edu->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        memset(edu, 0, sizeof(*edu));
        return err;
    }
    hs_common_pci_msi_config_t mcfg;
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.vector_count = 1;
    mcfg.maskable = 1;
    err = hs_common_pci_msi_init(&edu->ep.dev, &mcfg, NULL);
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_pci_endpoint_deinit(&edu->ep);
        memset(edu, 0, sizeof(*edu));
        return err;
    }
    edu->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_edu_deinit(hs_common_pci_edu_t *edu)
{
    if(edu == NULL)
    {
        return;
    }
    if(edu->flags.initialized)
    {
        hs_common_pci_endpoint_deinit(&edu->ep);
    }
    memset(edu, 0, sizeof(*edu));
}

hs_common_pci_error_t hs_common_pci_edu_loop(hs_common_pci_edu_t *edu)
{
    if(edu == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!edu->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    return hs_common_pci_endpoint_loop(&edu->ep);
}

hs_common_pci_device_t *hs_common_pci_edu_device_get(hs_common_pci_edu_t *edu)
{
    if(edu == NULL)
    {
        return NULL;
    }
    return &edu->ep.dev;
}
