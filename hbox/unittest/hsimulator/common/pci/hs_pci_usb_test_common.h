#ifndef __HS_PCI_USB_TEST_COMMON_H__
#define __HS_PCI_USB_TEST_COMMON_H__
#include "hs_pci_test_common.h"
#include "../usb/hs_usb_test_common.h"

static inline void hs_pci_usb_test_buf_wr32(uint32_t addr, uint32_t v)
{
    hs_common_pci_store_le32(hs_pci_test_mem_buf + addr, v);
}

static inline void hs_pci_usb_test_buf_wr64(uint32_t addr, uint64_t v)
{
    hs_common_pci_store_le32(hs_pci_test_mem_buf + addr, (uint32_t)v);
    hs_common_pci_store_le32(hs_pci_test_mem_buf + addr + 4, (uint32_t)(v >> 32));
}

static inline uint32_t hs_pci_usb_test_buf_rd32(uint32_t addr)
{
    return hs_common_pci_load_le32(hs_pci_test_mem_buf + addr);
}

static inline void hs_pci_usb_test_trb_write(uint32_t addr, uint64_t param, uint32_t status, uint32_t control)
{
    hs_pci_usb_test_buf_wr64(addr, param);
    hs_pci_usb_test_buf_wr32(addr + 8, status);
    hs_pci_usb_test_buf_wr32(addr + 12, control);
}

static inline void hs_pci_usb_test_conf_event_ring(hs_common_pci_device_t *dev, uint32_t ascratch)
{
    (void)ascratch;
    hs_pci_usb_test_buf_wr64(0x8000, 0x9000);
    hs_common_pci_store_le16(hs_pci_test_mem_buf + 0x8008, 64);
    (void)hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_ERSTSZ, 4, 1);
    (void)hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_ERSTBA, 4, 0x8000);
    (void)hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_ERSTBA + 4, 4, 0);
    (void)hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_ERDP, 4, 0x9000);
    (void)hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_ERDP + 4, 4, 0);
}

#endif
