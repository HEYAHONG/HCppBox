#include "hs_pci_test_common.h"

static bool test_msi(void)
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
    hs_common_pci_msi_config_t mcfg;
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.vector_count = 1;
    mcfg.maskable = 1;
    uint8_t off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(&dev, &mcfg, &off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK &&
            (v & HS_COMMON_PCI_STATUS_INTERRUPT) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, off + 4, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, off + 8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, off + 0x0c, 2, 0x0066) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, off + 2, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    HS_PCI_TEST_CHECK(msi.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK &&
            (v & HS_COMMON_PCI_STATUS_INTERRUPT) == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee00000ull && msi.last_data == 0x66u);
    HS_PCI_TEST_CHECK(intx.calls == 2);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, off + 2, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 3 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK &&
            (v & HS_COMMON_PCI_STATUS_INTERRUPT) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 4 && intx.level == 0);
    hs_common_pci_device_deinit(&dev);
    return true;
}

static bool test_msix(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, &lock, &msi, &intx);
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2,
            HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    hs_common_pci_msix_config_t mcfg;
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.entries = 4;
    mcfg.table_bar = 0;
    mcfg.table_offset = 0x100;
    mcfg.pba_bar = 0;
    mcfg.pba_offset = 0x200;
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(&dev, &mcfg) == HS_COMMON_PCI_OK);
    uint8_t off = dev.caps.msix_offset;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x100, 4, 0xfee01000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x104, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x108, 4, 0x0077u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x10c, 4, 0) == HS_COMMON_PCI_OK);

    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, off + 2, 2, 0x8000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    HS_PCI_TEST_CHECK(msi.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee01000ull && msi.last_data == 0x77u);
    HS_PCI_TEST_CHECK(intx.calls == 2);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, off + 2, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 3 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK &&
            (v & HS_COMMON_PCI_STATUS_INTERRUPT) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 4 && intx.level == 0);
    hs_common_pci_device_deinit(&dev);
    return true;
}

static bool run(void)
{
    return test_msi() && test_msix();
}

int main(void)
{
    return run() ? 0 : 1;
}
