/***************************************************************
 * Name:      ehci_desc.c
 * Purpose:   实现EHCI qTD/QH内存读写
 **************************************************************/
#include "ehci_internal.h"

hs_common_usb_error_t hs_common_usb_ehci_qtd_read_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, hs_common_usb_ehci_qtd_t *qtd)
{
    if(ehci == NULL || qtd == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t raw[32];
    hs_common_usb_error_t err = hs_common_usb_guest_mem_read(&ehci->mem, addr, raw,
            sizeof(raw));
    if(err != HS_COMMON_USB_OK)
    {
        return err;
    }
    qtd->next = hs_common_usb_load_le32(raw + 0);
    qtd->altnext = hs_common_usb_load_le32(raw + 4);
    qtd->token = hs_common_usb_load_le32(raw + 8);
    for(uint32_t i = 0; i < 5u; i++)
    {
        qtd->bufptr[i] = hs_common_usb_load_le32(raw + 12 + i * 4u);
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_ehci_qtd_write_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, const hs_common_usb_ehci_qtd_t *qtd)
{
    if(ehci == NULL || qtd == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t raw[32];
    hs_common_usb_store_le32(raw + 0, qtd->next);
    hs_common_usb_store_le32(raw + 4, qtd->altnext);
    hs_common_usb_store_le32(raw + 8, qtd->token);
    for(uint32_t i = 0; i < 5u; i++)
    {
        hs_common_usb_store_le32(raw + 12 + i * 4u, qtd->bufptr[i]);
    }
    return hs_common_usb_guest_mem_write(&ehci->mem, addr, raw, sizeof(raw));
}

hs_common_usb_error_t hs_common_usb_ehci_qh_read_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, hs_common_usb_ehci_qh_t *qh)
{
    if(ehci == NULL || qh == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t raw[48];
    hs_common_usb_error_t err = hs_common_usb_guest_mem_read(&ehci->mem, addr, raw,
            sizeof(raw));
    if(err != HS_COMMON_USB_OK)
    {
        return err;
    }
    qh->next = hs_common_usb_load_le32(raw + 0);
    qh->epchar = hs_common_usb_load_le32(raw + 4);
    qh->epcap = hs_common_usb_load_le32(raw + 8);
    qh->current_qtd = hs_common_usb_load_le32(raw + 12);
    qh->next_qtd = hs_common_usb_load_le32(raw + 16);
    qh->altnext_qtd = hs_common_usb_load_le32(raw + 20);
    qh->token = hs_common_usb_load_le32(raw + 24);
    for(uint32_t i = 0; i < 5u; i++)
    {
        qh->bufptr[i] = hs_common_usb_load_le32(raw + 28 + i * 4u);
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_ehci_qh_write_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, const hs_common_usb_ehci_qh_t *qh)
{
    if(ehci == NULL || qh == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t raw[48];
    hs_common_usb_store_le32(raw + 0, qh->next);
    hs_common_usb_store_le32(raw + 4, qh->epchar);
    hs_common_usb_store_le32(raw + 8, qh->epcap);
    hs_common_usb_store_le32(raw + 12, qh->current_qtd);
    hs_common_usb_store_le32(raw + 16, qh->next_qtd);
    hs_common_usb_store_le32(raw + 20, qh->altnext_qtd);
    hs_common_usb_store_le32(raw + 24, qh->token);
    for(uint32_t i = 0; i < 5u; i++)
    {
        hs_common_usb_store_le32(raw + 28 + i * 4u, qh->bufptr[i]);
    }
    return hs_common_usb_guest_mem_write(&ehci->mem, addr, raw, sizeof(raw));
}

