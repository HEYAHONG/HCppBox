#include "hs_pci_usb_test_common.h"

static hs_common_pci_xhci_t g_dev;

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
    hs_common_pci_xhci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.usb_lock = usb_lock;
    cfg.msi_send = hs_pci_test_msi_cb;
    cfg.msi_usr = &msi;
    cfg.msi_enable = 1;
    cfg.msix_enable = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_get_size() == sizeof(hs_common_pci_xhci_t));
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_init(&g_dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_xhci_device_get(&g_dev);
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_controller_get(&g_dev) != NULL);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x000d1b36u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x0c033001u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 1));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == 0x10000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0xffff0004u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x14, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x40000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x01000040u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x04000108u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x02000002u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x44, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40, 1, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1020, 4, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1020, 4, &bv) == HS_COMMON_PCI_OK && bv == 2);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2000, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    uint8_t msi_off = 0, msix_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &msi_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSIX, &msix_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, msix_off + 4, 4, &v) == HS_COMMON_PCI_OK && (v & 0xfffffff8u) == 0x8000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, msix_off + 8, 4, &v) == HS_COMMON_PCI_OK && (v & 0xfffffff8u) == 0x9000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x8000, 4, 0x12345678u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x8000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x12345678u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x9000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    hs_common_pci_xhci_deinit(&g_dev);
    hs_common_pci_xhci_deinit(&g_dev);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0);
    HS_PCI_TEST_CHECK(ulock.depth == 0 && ulock.nested_errors == 0);
    cfg.lock.lock = reinterpret_cast<void (*)(hs_common_pci_lock_t *)>(hs_usb_test_lock_cb);
    cfg.lock.unlock = reinterpret_cast<void (*)(hs_common_pci_lock_t *)>(hs_usb_test_unlock_cb);
    cfg.lock.usr = &ulock;
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_init(&g_dev, &cfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
