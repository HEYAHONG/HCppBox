#include "hs_pci_test_common.h"

static hs_common_pci_edu_t g_edu;

static bool run(void)
{
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_common_pci_edu_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.msi_send = hs_pci_test_msi_cb;
    cfg.msi_usr = &msi;
    HS_PCI_TEST_CHECK(hs_common_pci_edu_init(&g_edu, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_edu_device_get(&g_edu);
    uint8_t msi_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &msi_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x10000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x60, 4, 0x1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x1);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.rises == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x60, 4, 0x100) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x101);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x64, 4, 0x1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x64, 4, 0x100) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0 && intx.falls == 1);

    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER | HS_COMMON_PCI_CMD_INTX_DISABLE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x60, 4, 0x1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 3 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x64, 4, 0x1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 4 && intx.level == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 2, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 4, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 0x0c, 2, 0x0055) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x60, 4, 0x2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee00000ull && msi.last_data == 0x55u);
    HS_PCI_TEST_CHECK(intx.calls == 4);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x60, 4, 0x4) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 2);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x64, 4, 0x6) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x60, 4, 0x1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 5 && intx.level == 1);
    hs_common_pci_edu_deinit(&g_edu);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
