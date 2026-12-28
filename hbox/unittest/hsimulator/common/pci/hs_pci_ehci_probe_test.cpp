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
    hs_common_pci_ehci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.usb_lock = usb_lock;
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_get_size() == sizeof(hs_common_pci_ehci_t));
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_init(&g_dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_ehci_device_get(&g_dev);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_controller_get(&g_dev) != NULL);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x24cd8086u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x0c032002u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x3c, 4, &v) == HS_COMMON_PCI_OK && (v & 0xff00u) == 0x0400u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0xfffff000u);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x20);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x0100);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x06);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 1, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x21, 4, &bv) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 4, &bv) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x28, 4, 0x3f) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x28, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x3f);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x28, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    hs_common_pci_ehci_deinit(&g_dev);
    hs_common_pci_ehci_deinit(&g_dev);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0);
    HS_PCI_TEST_CHECK(ulock.depth == 0 && ulock.nested_errors == 0);
    cfg.lock.lock = reinterpret_cast<void (*)(hs_common_pci_lock_t *)>(hs_usb_test_lock_cb);
    cfg.lock.unlock = reinterpret_cast<void (*)(hs_common_pci_lock_t *)>(hs_usb_test_unlock_cb);
    cfg.lock.usr = &ulock;
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_init(&g_dev, &cfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
