/***************************************************************
 * Name:      pci_rtl8169_tx.c
 * Purpose:   实现RTL8169 TX描述符环
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_rtl8169_internal.h"
#include "../../pci_guest_mem.h"
#include "../../pci_util.h"
#include <string.h>

void hs_common_pci_rtl8169_tx_poll_locked(hs_common_pci_rtl8169_t *dev)
{
    if(dev == NULL || (dev->cr & HS_COMMON_PCI_RTL8169_CR_TE) == 0)
    {
        return;
    }
    uint64_t base = (uint64_t)dev->tx_ring.addr_lo |
                    ((uint64_t)dev->tx_ring.addr_hi << 32);
    if(base == 0)
    {
        return;
    }
    bool frame_ok = false;
    for(uint32_t guard = 0; guard < HS_COMMON_PCI_RTL8169_RING_ENTRIES_MAX; guard++)
    {
        uint64_t desc_addr = base + (uint64_t)dev->tx_ring.index * 16u;
        uint8_t desc[16];
        if(hs_common_pci_guest_mem_read(&dev->ep.dev.mem, desc_addr, desc, sizeof(desc)) !=
           HS_COMMON_PCI_OK)
        {
            dev->isr |= HS_COMMON_PCI_RTL8169_ISR_TER;
            break;
        }
        uint32_t flags = hs_common_pci_load_le32(desc);
        if((flags & HS_COMMON_PCI_RTL8169_DESC_OWN) == 0)
        {
            break;
        }
        uint32_t size = flags & HS_COMMON_PCI_RTL8169_DESC_SIZE_MASK;
        uint64_t addr = hs_common_pci_load_le64(desc + 8u);
        if((flags & HS_COMMON_PCI_RTL8169_DESC_FS) != 0)
        {
            dev->tx_len = 0;
        }
        bool err = false;
        if(size == 0 || size > HS_COMMON_PCI_RTL8169_FRAME_MAX)
        {
            err = true;
        }
        if((flags & HS_COMMON_PCI_RTL8169_DESC_FS) == 0 && dev->tx_len == 0)
        {
            err = true;
        }
        if(!err && (uint64_t)dev->tx_len + size > HS_COMMON_PCI_RTL8169_FRAME_MAX)
        {
            err = true;
        }
        if(!err && hs_common_pci_guest_mem_read(&dev->ep.dev.mem, addr,
                dev->tx_buf + dev->tx_len, size) != HS_COMMON_PCI_OK)
        {
            err = true;
        }
        if(err)
        {
            dev->isr |= HS_COMMON_PCI_RTL8169_ISR_TER;
            dev->tx_len = 0;
        }
        else
        {
            dev->tx_len += size;
            if((flags & HS_COMMON_PCI_RTL8169_DESC_LS) != 0)
            {
                bool ok = true;
                if(dev->tx != NULL)
                {
                    ok = dev->tx(dev->tx_usr, dev, dev->tx_buf, dev->tx_len);
                }
                if(ok)
                {
                    frame_ok = true;
                }
                else
                {
                    dev->isr |= HS_COMMON_PCI_RTL8169_ISR_TER;
                }
                dev->tx_len = 0;
            }
        }
        uint8_t wbuf[4];
        uint32_t write_flags = flags & HS_COMMON_PCI_RTL8169_DESC_TXSTA;
        hs_common_pci_store_le32(wbuf, write_flags);
        if(hs_common_pci_guest_mem_write(&dev->ep.dev.mem, desc_addr, wbuf, sizeof(wbuf)) !=
           HS_COMMON_PCI_OK)
        {
            dev->isr |= HS_COMMON_PCI_RTL8169_ISR_TER;
            break;
        }
        if((flags & HS_COMMON_PCI_RTL8169_DESC_EOR) != 0)
        {
            dev->tx_ring.index = 0;
        }
        else
        {
            uint16_t next = (uint16_t)(dev->tx_ring.index + 1u);
            if(next >= HS_COMMON_PCI_RTL8169_RING_ENTRIES_MAX)
            {
                next = 0;
            }
            dev->tx_ring.index = next;
        }
    }
    if(frame_ok)
    {
        dev->isr |= HS_COMMON_PCI_RTL8169_ISR_TOK;
    }
}
