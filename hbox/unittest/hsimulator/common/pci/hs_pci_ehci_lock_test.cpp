#include "hs_pci_usb_test_common.h"

static hs_common_pci_ehci_t g_dev;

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
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_ehci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.usb_lock = usb_lock;
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_init(&g_dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_ehci_device_get(&g_dev);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_EHCI_REG_USBINTR, 4, HS_COMMON_USB_EHCI_USBSTS_PCD) == HS_COMMON_PCI_OK);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    static hs_common_usb_hid_mouse_t mouse;
    HS_PCI_TEST_CHECK(hs_common_usb_hid_mouse_init(&mouse, &hcfg) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_usb_attach(&g_dev, 0,
            hs_common_usb_hid_mouse_device_get(&mouse)) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_loop(&g_dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    HS_PCI_TEST_CHECK(ulock.depth == 0 && ulock.nested_errors == 0 && ulock.unlock_errors == 0);
    hs_common_pci_ehci_deinit(&g_dev);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    hs_common_usb_hid_mouse_deinit(&mouse);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
