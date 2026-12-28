#include "hs_usb_xhci_test_common.h"

static hs_common_usb_xhci_t g_xhci;
static hs_common_usb_hid_keyboard_t g_kbd;

static bool run(void)
{
    hs_usb_test_mem_t mem;
    hs_usb_test_mem_init(&mem);
    hs_usb_test_lock_t lock;
    hs_usb_test_lock_init(&lock);
    hs_common_usb_lock_t ulock;
    hs_usb_test_lock_get(&lock, &ulock);
    hs_usb_test_irq_t irq;
    hs_usb_test_irq_init(&irq);
    hs_common_usb_xhci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_usb_test_guest_mem(&mem);
    cfg.lock = ulock;
    cfg.irq = hs_usb_test_irq_cb;
    cfg.irq_usr = &irq;
    HS_USB_TEST_CHECK(hs_common_usb_xhci_get_size() == sizeof(hs_common_usb_xhci_t));
    HS_USB_TEST_CHECK(hs_common_usb_xhci_init(&g_xhci, &cfg) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x00, 4) == 0x01000040u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x04, 4) == 0x04000108u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x10, 4) == 0x00080001u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x14, 4) == 0x2000u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x18, 4) == 0x1000u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x20, 4) == 0x02000002u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x24, 4) == 0x20425355u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x28, 4) == 0x00000401u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBCMD, 4) == 0);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) == 1);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_PAGESIZE, 4) == 1);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4) == 0x2a0u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, 0x00, 8) == 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_DNCTRL, 4, 0xffffffffu);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_DNCTRL, 4) == 0xffffu);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_CONFIG, 4, 0xff);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_CONFIG, 4) == 0xff);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP, 4, 0x1234567f);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP, 4) == 0x12345640u);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP + 4, 4, 0x11223344u);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP + 4, 4) == 0x11223344u);

    hs_usb_test_xhci_event_ring_setup(&g_xhci);
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) & HS_COMMON_USB_XHCI_STS_HCE) == 0);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_ERSTSZ, 4) == 1);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_ERSTBA, 4) == 0x8000);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_IMAN, 4, HS_COMMON_USB_XHCI_IMAN_IE);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_IMAN, 4) == HS_COMMON_USB_XHCI_IMAN_IE);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_IMOD, 4, 0x1234);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_IMOD, 4) == 0x1234);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_USBCMD, 4,
            HS_COMMON_USB_XHCI_CMD_RS | HS_COMMON_USB_XHCI_CMD_INTE);
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) & HS_COMMON_USB_XHCI_STS_HCH) == 0);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_loop(&g_xhci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_MFINDEX, 4) == 8);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_USBCMD, 4, 0);
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) & HS_COMMON_USB_XHCI_STS_HCH) != 0);

    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &hcfg) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *usbdev = hs_common_usb_hid_keyboard_device_get(&g_kbd);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_usb_attach(&g_xhci, 0, usbdev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4) ==
            (HS_COMMON_USB_XHCI_PORTSC_PP | HS_COMMON_USB_XHCI_PORTSC_CCS |
             (HS_COMMON_USB_XHCI_SPEED_HIGH << HS_COMMON_USB_XHCI_PORTSC_SPEED_SHIFT) |
             (HS_COMMON_USB_XHCI_PLS_POLLING << HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) |
             HS_COMMON_USB_XHCI_PORTSC_CSC));
    HS_USB_TEST_CHECK(hs_common_usb_xhci_usb_attach(&g_xhci, 1, usbdev) == HS_COMMON_USB_ERR_BUSY);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4, HS_COMMON_USB_XHCI_PORTSC_PR);
    uint64_t psc = hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4);
    HS_USB_TEST_CHECK((psc & (HS_COMMON_USB_XHCI_PORTSC_PED | HS_COMMON_USB_XHCI_PORTSC_PRC)) ==
            (HS_COMMON_USB_XHCI_PORTSC_PED | HS_COMMON_USB_XHCI_PORTSC_PRC));
    HS_USB_TEST_CHECK(((psc >> HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) & 0xf) == HS_COMMON_USB_XHCI_PLS_U0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4, HS_COMMON_USB_XHCI_PORTSC_PRC);
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4) & HS_COMMON_USB_XHCI_PORTSC_PRC) == 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4,
            HS_COMMON_USB_XHCI_PORTSC_PP | HS_COMMON_USB_XHCI_PORTSC_LWS |
            (HS_COMMON_USB_XHCI_PLS_U3 << HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT));
    HS_USB_TEST_CHECK(((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4) >>
            HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) & 0xf) == HS_COMMON_USB_XHCI_PLS_U3);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4,
            HS_COMMON_USB_XHCI_PORTSC_PP | HS_COMMON_USB_XHCI_PORTSC_PLC |
            HS_COMMON_USB_XHCI_PORTSC_LWS | (2u << HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT));
    HS_USB_TEST_CHECK(((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4) >>
            HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) & 0xf) == HS_COMMON_USB_XHCI_PLS_U3);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE, 4, 0);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_usb_detach(&g_xhci, 0) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4) & HS_COMMON_USB_XHCI_PORTSC_CCS) == 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_USBCMD, 4, HS_COMMON_USB_XHCI_CMD_HCRST);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) == 1);
    hs_common_usb_xhci_deinit(&g_xhci);
    hs_common_usb_xhci_deinit(&g_xhci);
    HS_USB_TEST_CHECK(lock.depth == 0 && lock.nested_errors == 0 && lock.unlock_errors == 0);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
