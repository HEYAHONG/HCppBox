#include "hs_pci_test_common.h"

static hs_common_pci_edu_t g_edu;

static bool run(void)
{
    hs_common_pci_edu_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.fact_steps = 2;
    HS_PCI_TEST_CHECK(hs_common_pci_edu_get_size() == sizeof(hs_common_pci_edu_t));
    HS_PCI_TEST_CHECK(hs_common_pci_edu_init(&g_edu, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_edu_device_get(&g_edu);
    HS_PCI_TEST_CHECK(dev == &g_edu.ep.dev);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x11e81234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0xff000010u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == HS_COMMON_PCI_EDU_BAR0_SIZE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0xfff00000u);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x10000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(dev, 0) == 0x10000000u);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 2, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x010000edu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x04, 4, 0x12345678u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 0xedcba987u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40, 4, &bv) == HS_COMMON_PCI_OK && bv == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40, 8, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0xa0, 8, &bv) == HS_COMMON_PCI_OK && bv == ~0ull);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 5) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 4, &bv) == HS_COMMON_PCI_OK && (bv & 1u) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 9) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x08, 4, &bv) == HS_COMMON_PCI_OK && bv == 5);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x08, 4, &bv) == HS_COMMON_PCI_OK && bv == 5);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x08, 4, &bv) == HS_COMMON_PCI_OK && bv == 120);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 4, &bv) == HS_COMMON_PCI_OK && (bv & 1u) == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x08, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x20, 4, 0x80) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x80);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 4, &bv) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x08, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    hs_common_pci_edu_deinit(&g_edu);
    hs_common_pci_edu_deinit(&g_edu);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
