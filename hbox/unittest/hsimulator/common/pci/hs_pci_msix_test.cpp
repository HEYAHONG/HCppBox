#include "hs_pci_test_common.h"

static bool setup_msix_dev(hs_common_pci_device_t *dev, hs_pci_test_ops_state_t *st,
        hs_pci_test_msi_t *msi, hs_pci_test_lock_t *lock,
        const hs_common_pci_msix_config_t *mcfg)
{
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, st, NULL, lock, msi, NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(dev, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(dev, mcfg) == HS_COMMON_PCI_OK);
    return true;
}

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_common_pci_device_config_t cfg;
    hs_common_pci_msix_config_t mcfg;
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.entries = 4;
    mcfg.table_bar = 0;
    mcfg.table_offset = 0x100;
    mcfg.pba_bar = 0;
    mcfg.pba_offset = 0x200;
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(setup_msix_dev(&dev, &st, &msi, &lock, &mcfg));
    HS_PCI_TEST_CHECK(dev.caps.msix_offset == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_msix_entries_get(&dev) == 4);
    HS_PCI_TEST_CHECK(!hs_common_pci_msix_enabled(&dev));
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x42, 2, &v) == HS_COMMON_PCI_OK && v == 0x0003u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x44, 4, &v) == HS_COMMON_PCI_OK && v == 0x100u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x48, 4, &v) == HS_COMMON_PCI_OK && v == 0x200u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x44, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x44, 4, &v) == HS_COMMON_PCI_OK && v == 0x100u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0x8000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_msix_enabled(&dev));

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x100, 4, 0xfee01000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x104, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x108, 4, 0xabc) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x10c, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x10c, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x10c, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x100, 4, &bv) == HS_COMMON_PCI_OK && bv == 0xfee01000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x108, 2, &bv) == HS_COMMON_PCI_OK && (bv & 0xffffu) == 0xabc);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x102, 2, 0x1234u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x100, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x12341000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x100, 8, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x200, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x200, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0x12341000ull && msi.last_data == 0xabcu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x110, 4, 0xfee02000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x114, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x118, 4, 0xdef) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0xc000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x200, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x2u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0x8000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 2 && msi.last_addr == 0xfee02000ull && msi.last_data == 0xdefu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x200, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x11c, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 2);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x200, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x2u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x11c, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 3 && msi.last_data == 0xdefu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x200, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 3);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x200, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x2u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 4 && msi.last_data == 0xdefu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 4) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(!hs_common_pci_msix_enabled(&dev));
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 4);
    hs_common_pci_device_deinit(&dev);

    /* init 校验 */
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, &lock, &msi, NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.entries = 0;
    mcfg.table_bar = 0;
    mcfg.table_offset = 0x100;
    mcfg.pba_bar = 0;
    mcfg.pba_offset = 0x200;
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(&dev, &mcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    mcfg.entries = 4;
    mcfg.table_bar = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(&dev, &mcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    mcfg.table_bar = 0;
    mcfg.table_offset = 0x101;
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(&dev, &mcfg) == HS_COMMON_PCI_ERR_ALIGN);
    mcfg.table_offset = 0x1f00;
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(&dev, &mcfg) == HS_COMMON_PCI_ERR_RANGE);
    mcfg.table_offset = 0x100;
    mcfg.pba_offset = 0x110;
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(&dev, &mcfg) == HS_COMMON_PCI_ERR_OVERLAP);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
