/***************************************************************
 * Name:      pci_rtl8169_phy.c
 * Purpose:   实现RTL8169 PHY与EEPROM
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_rtl8169_internal.h"
#include <string.h>

void hs_common_pci_rtl8169_phy_reset_locked(hs_common_pci_rtl8169_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(dev->phy_regs, 0, sizeof(dev->phy_regs));
    dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_BMCR] = 0x1140;
    uint16_t bmsr = 0x796d;
    if(!dev->flags.link_up)
    {
        bmsr &= (uint16_t)(~((1u << 2) | (1u << 5)));
    }
    dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_BMSR] = bmsr;
    dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_ID1] = 0x001c;
    dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_ID2] = 0xc910;
    dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_GBCR] = 0x0200;
    dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_GBSR] = 0x3800;
    dev->phy_regs[HS_COMMON_PCI_RTL8169_PHY_GBESR] = 0xa000;
}

uint16_t hs_common_pci_rtl8169_phy_read_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t reg)
{
    if(dev == NULL || reg >= 32u)
    {
        return 0;
    }
    return dev->phy_regs[reg];
}

void hs_common_pci_rtl8169_phy_write_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t reg, uint16_t value)
{
    if(dev == NULL || reg >= 32u)
    {
        return;
    }
    dev->phy_regs[reg] = value;
}

void hs_common_pci_rtl8169_phy_transaction_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t cmd)
{
    if(dev == NULL)
    {
        return;
    }
    uint32_t reg = (cmd >> 16) & 0x1fu;
    if((cmd & 0x80000000u) != 0)
    {
        dev->phyar = ((cmd & 0xffff0000u) & ~0x80000000u) |
                     (uint32_t)hs_common_pci_rtl8169_phy_read_locked(dev, reg);
    }
    else
    {
        hs_common_pci_rtl8169_phy_write_locked(dev, reg, (uint16_t)(cmd & 0xffffu));
        dev->phyar = (cmd & 0x7fff0000u);
    }
}

void hs_common_pci_rtl8169_eriar_transaction_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t cmd)
{
    if(dev == NULL)
    {
        return;
    }
    uint32_t reg = cmd & 0x0fffu;
    if((cmd & 0x80000000u) != 0)
    {
        dev->phydr = hs_common_pci_rtl8169_phy_read_locked(dev, reg);
        dev->phyar = cmd & ~0x80000000u;
    }
    else
    {
        hs_common_pci_rtl8169_phy_write_locked(dev, reg, (uint16_t)(cmd & 0xffffu));
    }
}

void hs_common_pci_rtl8169_eeprom_reset_locked(hs_common_pci_rtl8169_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    dev->eeprom.pins = 0;
    dev->eeprom.addr = 0;
    dev->eeprom.word = 0;
    dev->eeprom.cbit = 0;
    dev->eeprom.read = 0;
}

static uint16_t hs_common_pci_rtl8169_eeprom_read_word(const hs_common_pci_rtl8169_t *dev,
        uint32_t addr)
{
    switch(addr)
    {
    case 0x00:
        return 0x8129;
    case 0x07:
    case 0x08:
    case 0x09:
    {
        uint32_t base = (addr - 7u) * 2u;
        return (uint16_t)((uint16_t)dev->mac[base] |
                          ((uint16_t)dev->mac[base + 1u] << 8));
    }
    default:
        return 0;
    }
}

void hs_common_pci_rtl8169_eeprom_write_locked(hs_common_pci_rtl8169_t *dev,
        uint8_t pins)
{
    if(dev == NULL)
    {
        return;
    }
    if((pins & HS_COMMON_PCI_RTL8169_EEPROM_EEMODE_PRG) != 0)
    {
        uint32_t prev = dev->eeprom.pins;
        if(((pins & ~prev) & HS_COMMON_PCI_RTL8169_EEPROM_CLK) != 0)
        {
            uint32_t cbit = dev->eeprom.cbit;
            uint32_t addr = dev->eeprom.addr;
            if(dev->eeprom.read)
            {
                uint32_t word = dev->eeprom.word;
                if(cbit == 0)
                {
                    word = hs_common_pci_rtl8169_eeprom_read_word(dev, addr);
                    dev->eeprom.word = word;
                }
                if((word & (0x8000u >> cbit)) != 0)
                {
                    pins |= HS_COMMON_PCI_RTL8169_EEPROM_DOU;
                }
                else
                {
                    pins &= (uint8_t)(~HS_COMMON_PCI_RTL8169_EEPROM_DOU);
                }
                if(cbit >= 15)
                {
                    cbit = 0;
                    addr++;
                }
                else
                {
                    cbit++;
                }
                dev->eeprom.cbit = cbit;
                dev->eeprom.addr = addr;
            }
            else
            {
                if(cbit >= 3)
                {
                    addr = (addr << 1) |
                           (((pins & HS_COMMON_PCI_RTL8169_EEPROM_DIN) != 0) ? 1u : 0u);
                    dev->eeprom.addr = addr;
                }
                if(cbit >= 11)
                {
                    dev->eeprom.cbit = 0;
                    dev->eeprom.read = 1;
                }
                else
                {
                    dev->eeprom.cbit = cbit + 1;
                }
            }
        }
    }
    if((pins & HS_COMMON_PCI_RTL8169_EEPROM_SEL) == 0)
    {
        dev->eeprom.addr = 0;
        dev->eeprom.cbit = 0;
        dev->eeprom.read = 0;
    }
    dev->eeprom.pins = pins;
}
