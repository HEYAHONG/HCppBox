#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, &mem, &lock, &msi, &intx);
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    hs_common_pci_msi_config_t mcfg;
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.vector_count = 1;
    mcfg.maskable = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(&dev, &mcfg, NULL) == HS_COMMON_PCI_OK);
    hs_common_pci_msix_config_t mcfgx;
    memset(&mcfgx, 0, sizeof(mcfgx));
    mcfgx.entries = 1;
    mcfgx.table_bar = 0;
    mcfgx.table_offset = 0x100;
    mcfgx.pba_bar = 0;
    mcfgx.pba_offset = 0x200;
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(&dev, &mcfgx) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.rises == 1);
    HS_PCI_TEST_CHECK(intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_intx_level_get(&dev));
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK && (v & HS_COMMON_PCI_STATUS_INTERRUPT) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.falls == 1);

    uint8_t msi_off = 0;
    uint8_t msix_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&dev, HS_COMMON_PCI_CAP_ID_MSI, &msi_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&dev, HS_COMMON_PCI_CAP_ID_MSIX, &msix_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msi_off + 0x02, 2, 0x0001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msi_off + 0x04, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msi_off + 0x08, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msi_off + 0x0c, 2, 0x2222u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x2222u);
    HS_PCI_TEST_CHECK(intx.calls == 2);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x100, 4, 0xfee03000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x108, 4, 0x3333u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msix_off + 0x02, 2, 0x8000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 2 && msi.last_addr == 0xfee03000ull && msi.last_data == 0x3333u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msix_off + 0x02, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 3 && msi.last_data == 0x2222u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msi_off + 0x02, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 3 && intx.level == 1);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msi_off + 0x02, 2, 0x0001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, msi_off + 0x10, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, msi_off + 0x14, 4, &v) == HS_COMMON_PCI_OK && v == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, msi_off + 0x14, 4, &v) == HS_COMMON_PCI_OK && v == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(&dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(!hs_common_pci_msi_enabled(&dev));
    HS_PCI_TEST_CHECK(!hs_common_pci_msix_enabled(&dev));
    HS_PCI_TEST_CHECK(!hs_common_pci_device_intx_level_get(&dev));
    HS_PCI_TEST_CHECK(intx.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK && (v & HS_COMMON_PCI_STATUS_INTERRUPT) == 0);
    uint64_t bar_val = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x100, 4, &bar_val) != HS_COMMON_PCI_OK);
    hs_common_pci_device_deinit(&dev);

    memset(&st, 0, sizeof(st));
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_device_cfg_init(&cfg, &st, &mem, &lock, &msi, &intx);
    cfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_NONE;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_device_intx_level_get(&dev));
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
