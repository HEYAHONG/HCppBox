#include "hs_pci_usb_test_common.h"

static hs_common_pci_xhci_t g_dev;
static hs_common_usb_hid_mouse_t g_mouse;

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
    hs_common_pci_xhci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.usb_lock = usb_lock;
    cfg.msi_send = hs_pci_test_msi_cb;
    cfg.msi_usr = &msi;
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.msix_enable = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_init(&g_dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_xhci_device_get(&g_dev);
    uint8_t msix_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSIX, &msix_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x40000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x8000, 4, 0xfee02000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x8004, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x8008, 4, 0x0099u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x800c, 4, 0) == HS_COMMON_PCI_OK);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, msix_off + 2, 2, &v) == HS_COMMON_PCI_OK && (v & 0x7ffu) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msix_off + 2, 2, 0x8000) == HS_COMMON_PCI_OK);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_PCI_TEST_CHECK(hs_common_usb_hid_mouse_init(&g_mouse, &hcfg) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_usb_attach(&g_dev, 0,
            hs_common_usb_hid_mouse_device_get(&g_mouse)) == HS_COMMON_USB_OK);
    hs_pci_usb_test_conf_event_ring(dev, 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_IMAN, 4, HS_COMMON_USB_XHCI_IMAN_IE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_OP_USBCMD, 4,
            HS_COMMON_USB_XHCI_CMD_RS | HS_COMMON_USB_XHCI_CMD_INTE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee02000ull && msi.last_data == 0x99u);
    HS_PCI_TEST_CHECK(intx.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_IMAN, 4,
            HS_COMMON_USB_XHCI_IMAN_IP | HS_COMMON_USB_XHCI_IMAN_IE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && intx.calls == 0);
    hs_common_pci_xhci_deinit(&g_dev);
    hs_common_usb_hid_mouse_deinit(&g_mouse);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0);
    HS_PCI_TEST_CHECK(ulock.depth == 0 && ulock.nested_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
