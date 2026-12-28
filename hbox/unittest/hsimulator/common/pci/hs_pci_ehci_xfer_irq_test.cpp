#include "hs_pci_usb_test_common.h"

static hs_common_pci_ehci_t g_dev;
static hs_common_usb_hid_keyboard_t g_kbd;

static void wr_qtd(uint32_t addr, uint32_t next, uint32_t alt, uint32_t token, uint32_t buf0)
{
    hs_pci_usb_test_buf_wr32(addr + 0, next);
    hs_pci_usb_test_buf_wr32(addr + 4, alt);
    hs_pci_usb_test_buf_wr32(addr + 8, token);
    hs_pci_usb_test_buf_wr32(addr + 12, buf0);
    for(uint32_t i = 1; i < 5; i++) hs_pci_usb_test_buf_wr32(addr + 12 + i * 4, 0);
}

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
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_EHCI_REG_USBINTR, 4, HS_COMMON_USB_EHCI_USBSTS_INT) == HS_COMMON_PCI_OK);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_PCI_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &hcfg) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_usb_attach(&g_dev, 0,
            hs_common_usb_hid_keyboard_device_get(&g_kbd)) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(intx.calls == 0);

    uint32_t setup = 0x3000;
    hs_pci_test_mem_buf[setup + 0] = 0x80;
    hs_pci_test_mem_buf[setup + 1] = HS_COMMON_USB_REQ_GET_DESCRIPTOR;
    hs_common_pci_store_le16(hs_pci_test_mem_buf + setup + 2, 0x0100);
    hs_common_pci_store_le16(hs_pci_test_mem_buf + setup + 4, 0);
    hs_common_pci_store_le16(hs_pci_test_mem_buf + setup + 6, 18);
    hs_pci_usb_test_buf_wr32(0x1000 + 0, 1);
    hs_pci_usb_test_buf_wr32(0x1000 + 4, 0);
    hs_pci_usb_test_buf_wr32(0x1000 + 8, 0);
    hs_pci_usb_test_buf_wr32(0x1000 + 12, 0);
    hs_pci_usb_test_buf_wr32(0x1000 + 16, 0x1100);
    hs_pci_usb_test_buf_wr32(0x1000 + 20, 1);
    hs_pci_usb_test_buf_wr32(0x1000 + 24, 0);
    hs_pci_usb_test_buf_wr32(0x1000 + 28, 0);
    wr_qtd(0x1100, 0x1120, 1,
            (HS_COMMON_USB_EHCI_QTD_PID_SETUP << 8) | HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (8u << 16), setup);
    wr_qtd(0x1120, 0x1140, 1,
            (HS_COMMON_USB_EHCI_QTD_PID_IN << 8) | HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (18u << 16) | HS_COMMON_USB_EHCI_QTD_TOKEN_IOC, 0x4000);
    wr_qtd(0x1140, 1, 1,
            (HS_COMMON_USB_EHCI_QTD_PID_OUT << 8) | HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE, 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_EHCI_REG_ASYNCLISTADDR, 4, 0x1000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_EHCI_REG_USBCMD, 4,
            HS_COMMON_USB_EHCI_USBCMD_RS | HS_COMMON_USB_EHCI_USBCMD_ASE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_loop(&g_dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4000] == 18 && hs_pci_test_mem_buf[0x4001] == 1);
    HS_PCI_TEST_CHECK((hs_pci_usb_test_buf_rd32(0x1128) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_EHCI_REG_USBSTS, 4,
            HS_COMMON_USB_EHCI_USBSTS_INT) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    HS_PCI_TEST_CHECK(ulock.depth == 0 && ulock.nested_errors == 0 && ulock.unlock_errors == 0);
    hs_common_pci_ehci_deinit(&g_dev);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
