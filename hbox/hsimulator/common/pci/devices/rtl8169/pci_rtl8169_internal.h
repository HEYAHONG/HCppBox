/***************************************************************
 * Name:      pci_rtl8169_internal.h
 * Purpose:   声明RTL8169内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_RTL8169_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_RTL8169_INTERNAL_H__
#include "pci_rtl8169.h"

uint32_t hs_common_pci_rtl8169_reg_read32_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t word_offset);
void hs_common_pci_rtl8169_reg_write32_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t word_offset, uint32_t data, uint8_t byte_mask);
void hs_common_pci_rtl8169_irq_update_locked(hs_common_pci_rtl8169_t *dev);
void hs_common_pci_rtl8169_reset_locked(hs_common_pci_rtl8169_t *dev);

void hs_common_pci_rtl8169_phy_reset_locked(hs_common_pci_rtl8169_t *dev);
uint16_t hs_common_pci_rtl8169_phy_read_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t reg);
void hs_common_pci_rtl8169_phy_write_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t reg, uint16_t value);
void hs_common_pci_rtl8169_phy_transaction_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t cmd);
void hs_common_pci_rtl8169_eriar_transaction_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t cmd);
void hs_common_pci_rtl8169_eeprom_reset_locked(hs_common_pci_rtl8169_t *dev);
void hs_common_pci_rtl8169_eeprom_write_locked(hs_common_pci_rtl8169_t *dev,
        uint8_t pins);

void hs_common_pci_rtl8169_tx_poll_locked(hs_common_pci_rtl8169_t *dev);
hs_common_pci_error_t hs_common_pci_rtl8169_rx_inject_locked(
        hs_common_pci_rtl8169_t *dev, const uint8_t *frame, size_t len);

#endif // __HS_COMMON_PCI_DEVICE_RTL8169_INTERNAL_H__
