/***************************************************************
 * Name:      pci_rtl8169.c
 * Purpose:   实现RTL8169/RTL8168网卡设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_rtl8169.h"
#include "pci_rtl8169_internal.h"
#include "../../pci_msi.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

static uint32_t hs_common_pci_rtl8169_merge_lanes(uint32_t old, uint32_t data, uint8_t byte_mask)
{
    uint32_t mask = 0;
    for(uint8_t i = 0; i < 4u; i++)
    {
        if((byte_mask & (1u << i)) != 0)
        {
            mask |= 0xffu << (i * 8u);
        }
    }
    return (old & ~mask) | (data & mask);
}

void hs_common_pci_rtl8169_irq_update_locked(hs_common_pci_rtl8169_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    bool desired = ((dev->isr & dev->imr & HS_COMMON_PCI_RTL8169_ISR_VALID_MASK) != 0);
    if(desired != (dev->flags.irq_level != 0))
    {
        dev->flags.irq_level = desired ? 1u : 0u;
        (void)hs_common_pci_irq_set_locked(&dev->ep.dev, 0, desired);
    }
}

void hs_common_pci_rtl8169_reset_locked(hs_common_pci_rtl8169_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    dev->cr = 0;
    dev->imr = 0;
    dev->isr = 0;
    dev->phyar = 0;
    dev->phydr = 0;
    dev->rcr = HS_COMMON_PCI_RTL8169_RCR_DEFAULT;
    dev->rms = HS_COMMON_PCI_RTL8169_RMS_DEFAULT;
    dev->mtps = HS_COMMON_PCI_RTL8169_MTPS_DEFAULT;
    dev->cpcr = HS_COMMON_PCI_RTL8169_CPCR_DEFAULT;
    memset(&dev->tx_ring, 0, sizeof(dev->tx_ring));
    memset(&dev->rx_ring, 0, sizeof(dev->rx_ring));
    dev->tx_len = 0;
    hs_common_pci_rtl8169_eeprom_reset_locked(dev);
    hs_common_pci_rtl8169_phy_reset_locked(dev);
    hs_common_pci_rtl8169_irq_update_locked(dev);
}

uint32_t hs_common_pci_rtl8169_reg_read32_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t word_offset)
{
    if(dev == NULL)
    {
        return 0;
    }
    switch(word_offset)
    {
    case HS_COMMON_PCI_RTL8169_REG_IDR0:
        return (uint32_t)dev->mac[0] | ((uint32_t)dev->mac[1] << 8) |
               ((uint32_t)dev->mac[2] << 16) | ((uint32_t)dev->mac[3] << 24);
    case HS_COMMON_PCI_RTL8169_REG_IDR4:
        return (uint32_t)dev->mac[4] | ((uint32_t)dev->mac[5] << 8);
    case HS_COMMON_PCI_RTL8169_REG_MAR0:
        return (uint32_t)dev->mar[0] | ((uint32_t)dev->mar[1] << 8) |
               ((uint32_t)dev->mar[2] << 16) | ((uint32_t)dev->mar[3] << 24);
    case HS_COMMON_PCI_RTL8169_REG_MAR4:
        return (uint32_t)dev->mar[4] | ((uint32_t)dev->mar[5] << 8) |
               ((uint32_t)dev->mar[6] << 16) | ((uint32_t)dev->mar[7] << 24);
    case HS_COMMON_PCI_RTL8169_REG_TXDA1:
    case HS_COMMON_PCI_RTL8169_REG_TXHA1:
        return dev->tx_ring.addr_lo;
    case HS_COMMON_PCI_RTL8169_REG_TXDA2:
    case HS_COMMON_PCI_RTL8169_REG_TXHA2:
        return dev->tx_ring.addr_hi;
    case HS_COMMON_PCI_RTL8169_REG_CR32:
        return ((uint32_t)dev->cr) << 24;
    case HS_COMMON_PCI_RTL8169_REG_IMR:
        return (uint32_t)dev->imr | ((uint32_t)dev->isr << 16);
    case HS_COMMON_PCI_RTL8169_REG_TCR:
        return HS_COMMON_PCI_RTL8169_TCR_DEFAULT | HS_COMMON_PCI_RTL8169_XID_RTL8168B;
    case HS_COMMON_PCI_RTL8169_REG_RCR:
        return dev->rcr;
    case HS_COMMON_PCI_RTL8169_REG_9346:
        return dev->eeprom.pins & 0xffu;
    case HS_COMMON_PCI_RTL8169_REG_PHYAR:
    case HS_COMMON_PCI_RTL8169_REG_EPHAR:
    case HS_COMMON_PCI_RTL8169_REG_OCPAR:
    case HS_COMMON_PCI_RTL8169_REG_ERIAR:
        return dev->phyar;
    case HS_COMMON_PCI_RTL8169_REG_PHYS:
        return dev->flags.link_up ? HS_COMMON_PCI_RTL8169_PHYS_UP :
               HS_COMMON_PCI_RTL8169_PHYS_DOWN;
    case HS_COMMON_PCI_RTL8169_REG_ERIDR:
    case HS_COMMON_PCI_RTL8169_REG_OCPDR:
        return dev->phydr;
    case HS_COMMON_PCI_RTL8169_REG_RMS32:
        return ((uint32_t)dev->rms) << 16;
    case HS_COMMON_PCI_RTL8169_REG_CPCR:
        return dev->cpcr;
    case HS_COMMON_PCI_RTL8169_REG_RXDA1:
        return dev->rx_ring.addr_lo;
    case HS_COMMON_PCI_RTL8169_REG_RXDA2:
        return dev->rx_ring.addr_hi;
    case HS_COMMON_PCI_RTL8169_REG_MTPS:
        return dev->mtps;
    default:
        return 0;
    }
}

void hs_common_pci_rtl8169_reg_write32_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t word_offset, uint32_t data, uint8_t byte_mask)
{
    if(dev == NULL)
    {
        return;
    }
    switch(word_offset)
    {
    case HS_COMMON_PCI_RTL8169_REG_IDR0:
        for(uint8_t i = 0; i < 4u; i++)
        {
            if((byte_mask & (1u << i)) != 0)
            {
                dev->mac[i] = (uint8_t)((data >> (i * 8u)) & 0xffu);
            }
        }
        break;
    case HS_COMMON_PCI_RTL8169_REG_IDR4:
        for(uint8_t i = 0; i < 2u; i++)
        {
            if((byte_mask & (1u << i)) != 0)
            {
                dev->mac[4u + i] = (uint8_t)((data >> (i * 8u)) & 0xffu);
            }
        }
        break;
    case HS_COMMON_PCI_RTL8169_REG_MAR0:
        for(uint8_t i = 0; i < 4u; i++)
        {
            if((byte_mask & (1u << i)) != 0)
            {
                dev->mar[i] = (uint8_t)((data >> (i * 8u)) & 0xffu);
            }
        }
        break;
    case HS_COMMON_PCI_RTL8169_REG_MAR4:
        for(uint8_t i = 0; i < 4u; i++)
        {
            if((byte_mask & (1u << i)) != 0)
            {
                dev->mar[4u + i] = (uint8_t)((data >> (i * 8u)) & 0xffu);
            }
        }
        break;
    case HS_COMMON_PCI_RTL8169_REG_TXDA1:
    case HS_COMMON_PCI_RTL8169_REG_TXHA1:
        dev->tx_ring.addr_lo = hs_common_pci_rtl8169_merge_lanes(dev->tx_ring.addr_lo,
                data, byte_mask) & ~0xffu;
        break;
    case HS_COMMON_PCI_RTL8169_REG_TXDA2:
    case HS_COMMON_PCI_RTL8169_REG_TXHA2:
        dev->tx_ring.addr_hi = hs_common_pci_rtl8169_merge_lanes(dev->tx_ring.addr_hi,
                data, byte_mask);
        break;
    case HS_COMMON_PCI_RTL8169_REG_CR32:
        if((byte_mask & 0x08u) != 0)
        {
            uint8_t val = (uint8_t)((data >> 24) & 0xffu);
            dev->cr = val & HS_COMMON_PCI_RTL8169_CR_RW_MASK;
            if((val & HS_COMMON_PCI_RTL8169_CR_RST) != 0)
            {
                hs_common_pci_rtl8169_reset_locked(dev);
            }
        }
        break;
    case HS_COMMON_PCI_RTL8169_REG_TPOLL:
        if((byte_mask & 0x01u) != 0)
        {
            uint8_t val = (uint8_t)(data & 0xffu);
            if((val & HS_COMMON_PCI_RTL8169_TPOLL_FSW) != 0)
            {
                dev->isr |= HS_COMMON_PCI_RTL8169_ISR_SWI;
            }
            if((val & (HS_COMMON_PCI_RTL8169_TPOLL_NPQ | HS_COMMON_PCI_RTL8169_TPOLL_HPQ)) != 0)
            {
                hs_common_pci_rtl8169_tx_poll_locked(dev);
            }
        }
        break;
    case HS_COMMON_PCI_RTL8169_REG_IMR:
    {
        uint16_t new_imr = dev->imr;
        if((byte_mask & 0x01u) != 0)
        {
            new_imr = (uint16_t)((new_imr & 0xff00u) | (data & 0xffu));
        }
        if((byte_mask & 0x02u) != 0)
        {
            new_imr = (uint16_t)((new_imr & 0x00ffu) | (data & 0xff00u));
        }
        dev->imr = new_imr & HS_COMMON_PCI_RTL8169_ISR_VALID_MASK;
        uint16_t clr = 0;
        if((byte_mask & 0x04u) != 0)
        {
            clr |= (uint16_t)((data >> 16) & 0xffu);
        }
        if((byte_mask & 0x08u) != 0)
        {
            clr |= (uint16_t)(((data >> 24) & 0xffu) << 8);
        }
        dev->isr &= (uint16_t)(~clr);
        dev->isr &= HS_COMMON_PCI_RTL8169_ISR_VALID_MASK;
    }
    break;
    case HS_COMMON_PCI_RTL8169_REG_RCR:
        dev->rcr = (uint16_t)hs_common_pci_rtl8169_merge_lanes(dev->rcr, data, byte_mask);
        break;
    case HS_COMMON_PCI_RTL8169_REG_9346:
        if((byte_mask & 0x01u) != 0)
        {
            hs_common_pci_rtl8169_eeprom_write_locked(dev, (uint8_t)(data & 0xffu));
        }
        break;
    case HS_COMMON_PCI_RTL8169_REG_PHYAR:
    case HS_COMMON_PCI_RTL8169_REG_EPHAR:
    case HS_COMMON_PCI_RTL8169_REG_OCPAR:
    {
        uint32_t val = hs_common_pci_rtl8169_merge_lanes(dev->phyar, data, byte_mask);
        hs_common_pci_rtl8169_phy_transaction_locked(dev, val);
    }
    break;
    case HS_COMMON_PCI_RTL8169_REG_ERIAR:
    {
        uint32_t val = hs_common_pci_rtl8169_merge_lanes(0, data, byte_mask);
        hs_common_pci_rtl8169_eriar_transaction_locked(dev, val);
    }
    break;
    case HS_COMMON_PCI_RTL8169_REG_RMS32:
    {
        uint32_t val = hs_common_pci_rtl8169_merge_lanes((uint32_t)dev->rms << 16, data, byte_mask);
        dev->rms = (uint16_t)((val >> 16) & 0x1fffu);
    }
    break;
    case HS_COMMON_PCI_RTL8169_REG_CPCR:
        dev->cpcr = (uint16_t)hs_common_pci_rtl8169_merge_lanes(dev->cpcr, data, byte_mask);
        break;
    case HS_COMMON_PCI_RTL8169_REG_RXDA1:
        dev->rx_ring.addr_lo = hs_common_pci_rtl8169_merge_lanes(dev->rx_ring.addr_lo,
                data, byte_mask) & ~0xffu;
        break;
    case HS_COMMON_PCI_RTL8169_REG_RXDA2:
        dev->rx_ring.addr_hi = hs_common_pci_rtl8169_merge_lanes(dev->rx_ring.addr_hi,
                data, byte_mask);
        break;
    case HS_COMMON_PCI_RTL8169_REG_MTPS:
        dev->mtps = (uint16_t)hs_common_pci_rtl8169_merge_lanes(dev->mtps, data, byte_mask);
        break;
    default:
        break;
    }
}

static hs_common_pci_error_t hs_common_pci_rtl8169_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_bar_add(dev, 2, HS_COMMON_PCI_RTL8169_BAR2_SIZE, 0);
}

static bool hs_common_pci_rtl8169_ops_bar_access_valid(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    (void)dev;
    if(bar != 2 || offset >= HS_COMMON_PCI_RTL8169_BAR2_SIZE)
    {
        return false;
    }
    if(width != 1u && width != 2u && width != 4u)
    {
        return false;
    }
    return (uint64_t)width <= (uint64_t)HS_COMMON_PCI_RTL8169_BAR2_SIZE - offset;
}

static uint64_t hs_common_pci_rtl8169_ops_bar_read(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_rtl8169_t *rtl = (hs_common_pci_rtl8169_t *)dev->usr;
    if(offset >= 0x100u)
    {
        return 0;
    }
    uint32_t word = (uint32_t)offset & ~3u;
    uint32_t value = hs_common_pci_rtl8169_reg_read32_locked(rtl, word);
    uint32_t shift = ((uint32_t)offset & 3u) * 8u;
    value >>= shift;
    if(width < 4u)
    {
        value &= (1u << (width * 8u)) - 1u;
    }
    return value;
}

static void hs_common_pci_rtl8169_ops_bar_write(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data)
{
    (void)bar;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_rtl8169_t *rtl = (hs_common_pci_rtl8169_t *)dev->usr;
    if(offset < 0x100u)
    {
        uint32_t word = (uint32_t)offset & ~3u;
        uint32_t shift = ((uint32_t)offset & 3u) * 8u;
        uint32_t shifted = (uint32_t)data << shift;
        uint8_t byte_mask = (uint8_t)(((1u << width) - 1u) << ((uint32_t)offset & 3u));
        hs_common_pci_rtl8169_reg_write32_locked(rtl, word, shifted, byte_mask);
    }
    hs_common_pci_rtl8169_irq_update_locked(rtl);
}

static hs_common_pci_error_t hs_common_pci_rtl8169_ops_reset(hs_common_pci_device_t *dev, bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_rtl8169_reset_locked((hs_common_pci_rtl8169_t *)dev->usr);
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_rtl8169_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return HS_COMMON_PCI_OK;
}

static const hs_common_pci_device_ops_t hs_common_pci_rtl8169_ops =
{
    hs_common_pci_rtl8169_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_rtl8169_ops_bar_read,
    hs_common_pci_rtl8169_ops_bar_write,
    hs_common_pci_rtl8169_ops_bar_access_valid,
    hs_common_pci_rtl8169_ops_reset,
    hs_common_pci_rtl8169_ops_loop,
    NULL
};

size_t hs_common_pci_rtl8169_get_size(void)
{
    return sizeof(hs_common_pci_rtl8169_t);
}

hs_common_pci_error_t hs_common_pci_rtl8169_init(
        hs_common_pci_rtl8169_t *dev,
        const hs_common_pci_rtl8169_config_t *cfg)
{
    if(dev == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->tx = cfg->tx;
    dev->tx_usr = cfg->tx_usr;
    bool mac_zero = true;
    for(uint8_t i = 0; i < 6u; i++)
    {
        if(cfg->mac[i] != 0)
        {
            mac_zero = false;
        }
    }
    if(mac_zero)
    {
        static const uint8_t hs_common_pci_rtl8169_default_mac[6] = {0x52, 0x54, 0x00, 0x12, 0x34, 0x56};
        memcpy(dev->mac, hs_common_pci_rtl8169_default_mac, sizeof(hs_common_pci_rtl8169_default_mac));
    }
    else
    {
        memcpy(dev->mac, cfg->mac, sizeof(dev->mac));
    }
    dev->rcr = HS_COMMON_PCI_RTL8169_RCR_DEFAULT;
    dev->rms = HS_COMMON_PCI_RTL8169_RMS_DEFAULT;
    dev->mtps = HS_COMMON_PCI_RTL8169_MTPS_DEFAULT;
    dev->cpcr = HS_COMMON_PCI_RTL8169_CPCR_DEFAULT;
    dev->flags.msi_enable = cfg->msi_enable ? 1u : 0u;
    dev->flags.link_up = cfg->link_down ? 0u : 1u;
    hs_common_pci_rtl8169_eeprom_reset_locked(dev);
    hs_common_pci_rtl8169_phy_reset_locked(dev);
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_rtl8169_ops;
    epcfg.usr = dev;
    epcfg.mem = cfg->mem;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_RTL8169_VENDOR_ID : cfg->vendor_id;
    epcfg.device_id = (cfg->device_id == 0) ? HS_COMMON_PCI_RTL8169_DEVICE_ID : cfg->device_id;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = (cfg->revision == 0) ? HS_COMMON_PCI_RTL8169_REVISION : cfg->revision;
    epcfg.prog_if = 0;
    epcfg.subclass = 0;
    epcfg.class_code = 0x02;
    epcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    epcfg.pcie = 0;
    epcfg.pcie_cfg = NULL;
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
    }
    dev->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_rtl8169_deinit(hs_common_pci_rtl8169_t *dev)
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

hs_common_pci_error_t hs_common_pci_rtl8169_loop(hs_common_pci_rtl8169_t *dev)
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

hs_common_pci_device_t *hs_common_pci_rtl8169_device_get(hs_common_pci_rtl8169_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ep.dev;
}

hs_common_pci_error_t hs_common_pci_rtl8169_rx_inject(
        hs_common_pci_rtl8169_t *dev, const uint8_t *frame, size_t len)
{
    if(dev == NULL || frame == NULL || len == 0 ||
       len > HS_COMMON_PCI_RTL8169_FRAME_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_device_lock(&dev->ep.dev);
    hs_common_pci_error_t err = hs_common_pci_rtl8169_rx_inject_locked(dev, frame, len);
    hs_common_pci_device_unlock_and_flush(&dev->ep.dev);
    return err;
}

hs_common_pci_error_t hs_common_pci_rtl8169_link_set(
        hs_common_pci_rtl8169_t *dev, bool up)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_device_lock(&dev->ep.dev);
    if((dev->flags.link_up != 0) != up)
    {
        dev->flags.link_up = up ? 1u : 0u;
        uint16_t bmsr = dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_BMSR];
        if(up)
        {
            bmsr |= (uint16_t)((1u << 2) | (1u << 5));
        }
        else
        {
            bmsr &= (uint16_t)(~((1u << 2) | (1u << 5)));
        }
        dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_BMSR] = bmsr;
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_LCG;
        hs_common_pci_rtl8169_irq_update_locked(dev);
    }
    hs_common_pci_device_unlock_and_flush(&dev->ep.dev);
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_rtl8169_mac_get(
        const hs_common_pci_rtl8169_t *dev, uint8_t mac[6])
{
    if(dev == NULL || mac == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    memcpy(mac, dev->mac, sizeof(dev->mac));
    return HS_COMMON_PCI_OK;
}
