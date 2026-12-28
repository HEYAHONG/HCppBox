#include "hs_usb_test_common.h"

static hs_common_usb_ehci_t g_ehci;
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
    hs_common_usb_ehci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_usb_test_guest_mem(&mem);
    cfg.lock = ulock;
    cfg.irq = hs_usb_test_irq_cb;
    cfg.irq_usr = &irq;
    HS_USB_TEST_CHECK(hs_common_usb_ehci_get_size() == sizeof(hs_common_usb_ehci_t));
    HS_USB_TEST_CHECK(hs_common_usb_ehci_init(&g_ehci, &cfg) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x00, 1) == 0x20);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x02, 2) == 0x0100);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x04, 4) == 0x06);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x08, 4) == 0x80);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x20, 4) == HS_COMMON_USB_EHCI_DEFAULT_USBCMD);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_HALT) != 0);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x64, 4) == HS_COMMON_USB_EHCI_PORTSC_PPOWER);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x20, 1) == 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x28, 4, 0xff);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x28, 4) == 0x3f);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x34, 4, 0x12345678);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x34, 4) == 0x12345000);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x38, 4, 0x1234567f);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x38, 4) == 0x12345660);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x60, 4, 1);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x60, 4) == 1);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x30, 4, 0xabcd1234);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x30, 4) == 0xabcd1234);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x2c, 4, 0x1ff8);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_RS);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x24, 4, HS_COMMON_USB_EHCI_USBSTS_FLR);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_FLR) != 0);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x2c, 4) == 0x2000);

    hs_common_usb_ehci_mmio_write(&g_ehci, 0x24, 4, 0x3f);
    hs_usb_test_irq_init(&irq);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &hcfg) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *usbdev = hs_common_usb_hid_keyboard_device_get(&g_kbd);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_usb_attach(&g_ehci, 0, usbdev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_mmio_read(&g_ehci, 0x64, 4) ==
            (HS_COMMON_USB_EHCI_PORTSC_PPOWER | HS_COMMON_USB_EHCI_PORTSC_CCS | HS_COMMON_USB_EHCI_PORTSC_CSC));
    HS_USB_TEST_CHECK(hs_common_usb_ehci_usb_attach(&g_ehci, 1, usbdev) == HS_COMMON_USB_ERR_BUSY);
    HS_USB_TEST_CHECK(irq.rises == 1 && irq.level == 1);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_RS);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_PCD) != 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x24, 4, HS_COMMON_USB_EHCI_USBSTS_PCD);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_PCD) == 0);
    HS_USB_TEST_CHECK(irq.falls >= 1 && irq.level == 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x64, 4, HS_COMMON_USB_EHCI_PORTSC_PRESET);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x64, 4) & HS_COMMON_USB_EHCI_PORTSC_PRESET) != 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x64, 4, 0);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x64, 4) & (HS_COMMON_USB_EHCI_PORTSC_PED | HS_COMMON_USB_EHCI_PORTSC_PEDC)) ==
            (HS_COMMON_USB_EHCI_PORTSC_PED | HS_COMMON_USB_EHCI_PORTSC_PEDC));
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_RS | HS_COMMON_USB_EHCI_USBCMD_IAAD);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_IAA) != 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_HCRESET);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_HALT) != 0);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x64, 4) & (HS_COMMON_USB_EHCI_PORTSC_CCS | HS_COMMON_USB_EHCI_PORTSC_CSC)) ==
            (HS_COMMON_USB_EHCI_PORTSC_CCS | HS_COMMON_USB_EHCI_PORTSC_CSC));
    HS_USB_TEST_CHECK(hs_common_usb_ehci_usb_detach(&g_ehci, 0) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x64, 4) & HS_COMMON_USB_EHCI_PORTSC_CCS) == 0);
    hs_common_usb_ehci_deinit(&g_ehci);
    hs_common_usb_ehci_deinit(&g_ehci);
    HS_USB_TEST_CHECK(lock.depth == 0 && lock.nested_errors == 0 && lock.unlock_errors == 0);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
