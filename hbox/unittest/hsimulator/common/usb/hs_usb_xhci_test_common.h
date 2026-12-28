#ifndef __HS_USB_XHCI_TEST_COMMON_H__
#define __HS_USB_XHCI_TEST_COMMON_H__
#include "hs_usb_test_common.h"

static inline void hs_usb_test_trb_write(uint64_t addr, uint64_t param, uint32_t status, uint32_t control)
{
    hs_usb_test_mem_write_le64(addr, param);
    hs_usb_test_mem_write_le32(addr + 8, status);
    hs_usb_test_mem_write_le32(addr + 12, control);
}

static inline void hs_usb_test_trb_read(uint64_t addr, uint64_t *param, uint32_t *status, uint32_t *control)
{
    *param = hs_common_usb_load_le64(hs_usb_test_mem_buf + addr);
    *status = hs_common_usb_load_le32(hs_usb_test_mem_buf + addr + 8);
    *control = hs_common_usb_load_le32(hs_usb_test_mem_buf + addr + 12);
}

static inline uint32_t hs_usb_test_trb_ctrl(uint32_t type, uint32_t flags)
{
    return (type << HS_COMMON_USB_XHCI_TRB_TYPE_SHIFT) | flags | 1u;
}

static inline void hs_usb_test_xhci_event_ring_setup(hs_common_usb_xhci_t *xhci)
{
    hs_usb_test_mem_write_le64(0x8000, 0x9000);
    hs_usb_test_mem_write_le16(0x8008, 64);
    hs_common_usb_xhci_mmio_write(xhci, HS_COMMON_USB_XHCI_ERSTSZ, 4, 1);
    hs_common_usb_xhci_mmio_write(xhci, HS_COMMON_USB_XHCI_ERSTBA, 4, 0x8000);
    hs_common_usb_xhci_mmio_write(xhci, HS_COMMON_USB_XHCI_ERSTBA + 4, 4, 0);
    hs_common_usb_xhci_mmio_write(xhci, HS_COMMON_USB_XHCI_ERDP, 4, 0x9000);
    hs_common_usb_xhci_mmio_write(xhci, HS_COMMON_USB_XHCI_ERDP + 4, 4, 0);
}

static inline void hs_usb_test_xhci_cmd_ring_setup(hs_common_usb_xhci_t *xhci, uint64_t base)
{
    hs_common_usb_xhci_mmio_write(xhci, HS_COMMON_USB_XHCI_OP_CRCR, 4,
            (uint32_t)(base & ~0x3full) | HS_COMMON_USB_XHCI_CRCR_RCS);
    hs_common_usb_xhci_mmio_write(xhci, HS_COMMON_USB_XHCI_OP_CRCR + 4, 4, (uint32_t)(base >> 32));
}

#endif
