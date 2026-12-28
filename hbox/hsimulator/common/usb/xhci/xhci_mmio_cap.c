/***************************************************************
 * Name:      xhci_mmio_cap.c
 * Purpose:   实现XHCI能力寄存器数据
 **************************************************************/
#include "xhci_internal.h"

void hs_common_usb_xhci_cap_fill(uint8_t cap[0x30])
{
    for(uint32_t i = 0; i < 0x30u; i++)
    {
        cap[i] = 0;
    }
    hs_common_usb_store_le32(cap + 0x00, 0x01000040u);
    hs_common_usb_store_le32(cap + 0x04, 0x04000108u);
    hs_common_usb_store_le32(cap + 0x08, 0);
    hs_common_usb_store_le32(cap + 0x0c, 0);
    hs_common_usb_store_le32(cap + 0x10, 0x00080001u);
    hs_common_usb_store_le32(cap + 0x14, 0x00002000u);
    hs_common_usb_store_le32(cap + 0x18, 0x00001000u);
    hs_common_usb_store_le32(cap + 0x1c, 0);
    hs_common_usb_store_le32(cap + 0x20, 0x02000002u);
    hs_common_usb_store_le32(cap + 0x24, 0x20425355u);
    hs_common_usb_store_le32(cap + 0x28, 0x00000401u);
    hs_common_usb_store_le32(cap + 0x2c, 0);
}

