/***************************************************************
 * Name:      pci_rtl8169_rx.c
 * Purpose:   实现RTL8169 RX描述符环与注入
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_rtl8169_internal.h"
#include "../../pci_guest_mem.h"
#include "../../pci_util.h"
#include <string.h>

hs_common_pci_error_t hs_common_pci_rtl8169_rx_inject_locked(
        hs_common_pci_rtl8169_t *dev, const uint8_t *frame, size_t len)
{
    hs_common_pci_error_t err = HS_COMMON_PCI_OK;
    if(dev == NULL || frame == NULL || len == 0 ||
       len > HS_COMMON_PCI_RTL8169_FRAME_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if((dev->cr & HS_COMMON_PCI_RTL8169_CR_RE) == 0)
    {
        err = HS_COMMON_PCI_ERR_STATE;
        goto out;
    }
    uint64_t base = (uint64_t)dev->rx_ring.addr_lo |
                    ((uint64_t)dev->rx_ring.addr_hi << 32);
    if(base == 0)
    {
        err = HS_COMMON_PCI_ERR_STATE;
        goto out;
    }
    uint64_t desc_addr = base + (uint64_t)dev->rx_ring.index * 16u;
    uint8_t desc[16];
    if(hs_common_pci_guest_mem_read(&dev->ep.dev.mem, desc_addr, desc, sizeof(desc)) !=
       HS_COMMON_PCI_OK)
    {
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_RER;
        err = HS_COMMON_PCI_ERR_IO;
        goto out;
    }
    uint32_t flags = hs_common_pci_load_le32(desc);
    if((flags & HS_COMMON_PCI_RTL8169_DESC_OWN) == 0)
    {
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_RDU;
        err = HS_COMMON_PCI_ERR_BUSY;
        goto out;
    }
    uint32_t buf_size = flags & HS_COMMON_PCI_RTL8169_DESC_SIZE_MASK;
    if((uint64_t)buf_size < (uint64_t)len + 4u)
    {
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_RER;
        err = HS_COMMON_PCI_ERR_RANGE;
        goto out;
    }
    uint64_t addr = hs_common_pci_load_le64(desc + 8u);
    if(hs_common_pci_guest_mem_write(&dev->ep.dev.mem, addr, frame, len) != HS_COMMON_PCI_OK)
    {
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_RER;
        err = HS_COMMON_PCI_ERR_IO;
        goto out;
    }
    uint8_t zero4[4] = {0, 0, 0, 0};
    if(hs_common_pci_guest_mem_write(&dev->ep.dev.mem, addr + len, zero4, sizeof(zero4)) !=
       HS_COMMON_PCI_OK)
    {
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_RER;
        err = HS_COMMON_PCI_ERR_IO;
        goto out;
    }
    uint32_t new_flags = (flags & HS_COMMON_PCI_RTL8169_DESC_EOR) |
                         HS_COMMON_PCI_RTL8169_DESC_RXSTA |
                         (uint32_t)(len + 4u);
    uint8_t wbuf[4];
    hs_common_pci_store_le32(wbuf, new_flags);
    if(hs_common_pci_guest_mem_write(&dev->ep.dev.mem, desc_addr, wbuf, sizeof(wbuf)) !=
       HS_COMMON_PCI_OK)
    {
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_RER;
        err = HS_COMMON_PCI_ERR_IO;
        goto out;
    }
    if((flags & HS_COMMON_PCI_RTL8169_DESC_EOR) != 0)
    {
        dev->rx_ring.index = 0;
    }
    else
    {
        uint16_t next = (uint16_t)(dev->rx_ring.index + 1u);
        if(next >= HS_COMMON_PCI_RTL8169_RING_ENTRIES_MAX)
        {
            next = 0;
        }
        dev->rx_ring.index = next;
    }
    dev->isr |= HS_COMMON_PCI_RTL8169_ISR_ROK;
    err = HS_COMMON_PCI_OK;
out:
    hs_common_pci_rtl8169_irq_update_locked(dev);
    return err;
}
