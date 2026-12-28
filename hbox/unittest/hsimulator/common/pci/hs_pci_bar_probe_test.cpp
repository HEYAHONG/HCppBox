#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, NULL, NULL, NULL);
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(&dev, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(&dev, 0) == 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(&dev, 0) == 0);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x10, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xfffff000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x10, 4, 0x12345678u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x10, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x12345000u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(&dev, 0) == 0x12345000ull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x10, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xffffu) == 0x5000u);

    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 1, 0x2000, HS_COMMON_PCI_BAR_F_PREFETCH) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x14, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x14, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xffffe008u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x14, 4, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x14, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x20000008u);

    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 2, 0x10000, HS_COMMON_PCI_BAR_F_64) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(&dev, 2));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(&dev, 3));
    HS_PCI_TEST_CHECK(dev.bars[3].flags.upper != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 3, 0x10000, 0) == HS_COMMON_PCI_ERR_BUSY);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x18, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x1c, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x18, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xffff0004u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x1c, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x18, 4, 0x40000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x1c, 4, 0x00000001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x18, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x40000004u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x1c, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x00000001u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(&dev, 2) == 0x140000000ull);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(&dev, 3) == 0x140000000ull);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(&dev, 3) == 0x10000);

    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 4, 8, HS_COMMON_PCI_BAR_F_IO) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x20, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x20, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xfffffff9u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x20, 4, 0x100u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x20, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x101u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(&dev, 4) == 0x100);

    HS_PCI_TEST_CHECK(hs_common_pci_bar_rom_add(&dev, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(!hs_common_pci_bar_rom_enabled(&dev));
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x30, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x30, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xfffff001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x30, 4, 0xabcde801u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x30, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xabcde001u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_rom_enabled(&dev));
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x30, 4, 0xabcde800u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(!hs_common_pci_bar_rom_enabled(&dev));

    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 6, 0x1000, 0) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 5, 0x1000, HS_COMMON_PCI_BAR_F_64) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 5, 3, 0) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 5, 4, 0) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 5, 0x100000000ull, 0) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 5, 0x20000ull, HS_COMMON_PCI_BAR_F_IO) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(NULL, 0, 0x1000, 0) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_remove(&dev, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(!hs_common_pci_bar_present(&dev, 2) && !hs_common_pci_bar_present(&dev, 3));
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
