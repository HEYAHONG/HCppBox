#include "hs_pci_usb_test_common.h"

static hs_common_pci_ehci_t g_dev;
static hs_common_usb_hid_keyboard_t g_kbd;

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_usb_test_lock_t ulock;
    hs_usb_test_lock_init(&ulock);
    hs_common_usb_lock_t usb_lock;
    hs_usb_test_lock_get(&ulock, &usb_lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_ehci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.usb_lock = usb_lock;
    cfg.msi_send = hs_pci_test_msi_cb;
    cfg.msi_usr = &msi;
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.msi_enable = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_init(&g_dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_ehci_device_get(&g_dev);
    uint8_t msi_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &msi_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 2, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 4, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 0x0c, 2, 0x0044) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_EHCI_REG_USBINTR, 4, 0x3f) == HS_COMMON_PCI_OK);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_PCI_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &hcfg) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_usb_attach(&g_dev, 0,
            hs_common_usb_hid_keyboard_device_get(&g_kbd)) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee00000ull && msi.last_data == 0x44u);
    HS_PCI_TEST_CHECK(intx.calls == 0);
    uint64_t sts = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, HS_COMMON_USB_EHCI_REG_USBSTS, 4, &sts) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((sts & HS_COMMON_USB_EHCI_USBSTS_PCD) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_EHCI_REG_USBSTS, 4,
            HS_COMMON_USB_EHCI_USBSTS_PCD) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && intx.calls == 0);
    hs_common_pci_ehci_deinit(&g_dev);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0);
    HS_PCI_TEST_CHECK(ulock.depth == 0 && ulock.nested_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
