#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_common_pci_host_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.root_bus_num = 0;
    hcfg.windows[0].base = 0x40000000ull;
    hcfg.windows[0].size = 0x200000ull;
    hcfg.windows[1].base = 0x50000000ull;
    hcfg.windows[1].size = 0x10000ull;
    hs_common_pci_host_t host;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_OK);
    hs_common_pci_bus_t *root = hs_common_pci_host_root_bus_get(&host);

    hs_pci_test_ops_state_t st0, st2;
    memset(&st0, 0, sizeof(st0));
    memset(&st2, 0, sizeof(st2));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st0, NULL, NULL, NULL, NULL);
    hs_common_pci_device_t dev0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev0, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev0, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev0, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev0, 0x10, 4, 0x40000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x08, &dev0) == HS_COMMON_PCI_OK);

    uint64_t mv = 0;
    st0.bar_read_value = 0x1000;
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_write(&host, 0x40000010ull, 4, 0x11223344u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st0.last_bar_write_data == 0x11223344u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40000010ull, 4, &mv) == HS_COMMON_PCI_OK && mv == 0x1010u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40000020ull, 8, &mv) == HS_COMMON_PCI_OK && mv == 0x1020u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40000003ull, 1, &mv) == HS_COMMON_PCI_OK && mv == 0x03u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40100000ull, 4, &mv) == HS_COMMON_PCI_ERR_NOT_FOUND && mv == ~0ull);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x30000000ull, 4, &mv) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_write(&host, 0x30000000ull, 4, 0) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x50000000ull, 4, &mv) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40000000ull, 3, &mv) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40000001ull, 2, &mv) == HS_COMMON_PCI_ERR_ALIGN);
    /* 跨窗口末尾边界的访问不得匹配 */
    hcfg.windows[1].base = 0x50000000ull;
    hcfg.windows[1].size = 0x1001ull;
    host.windows[1].size = 0x1001ull;
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x50001000ull, 4, &mv) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_write(&host, 0x50001000ull, 4, 0) == HS_COMMON_PCI_ERR_NOT_FOUND);
    host.windows[1].size = 0x10000ull;

    hs_common_pci_bridge_config_t bcfg;
    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.type = HS_COMMON_PCI_BRIDGE_TYPE_PCI;
    bcfg.secondary_bus = 1;
    bcfg.subordinate_bus = 1;
    hs_common_pci_bridge_t bridge;
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_init(&bridge, &bcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_attach(&bridge, root, 0x10) == HS_COMMON_PCI_OK);
    hs_pci_test_device_cfg_init(&cfg, &st2, NULL, NULL, NULL, NULL);
    hs_common_pci_device_t dev2;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev2, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev2, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev2, 1, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev2, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev2, 0x10, 4, 0x40080000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev2, 0x14, 4, 0x40180000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bridge.child_bus, 0x08, &dev2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x20, 2, 0x4000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x22, 2, 0x4000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x24, 2, 0x4010) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x26, 2, 0x4010) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    st2.bar_read_value = 0x5000;
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40080010ull, 4, &mv) == HS_COMMON_PCI_OK && mv == 0x5010u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40180020ull, 4, &mv) == HS_COMMON_PCI_OK && mv == 0x5020u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40000010ull, 4, &mv) == HS_COMMON_PCI_OK && mv == 0x1010u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x04, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40080010ull, 4, &mv) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_host_mmio_read(&host, 0x40180020ull, 4, &mv) == HS_COMMON_PCI_ERR_NOT_FOUND);
    hs_common_pci_host_deinit(&host);

    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.windows[0].base = 0x40000000ull;
    hcfg.windows[0].size = 0x200000ull;
    hcfg.windows[1].base = 0x40100000ull;
    hcfg.windows[1].size = 0x1000ull;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_OVERLAP);
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.windows[0].base = 0x40000002ull;
    hcfg.windows[0].size = 0x1000ull;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.windows[0].base = UINT64_MAX - 0x100ull;
    hcfg.windows[0].size = 0x200ull;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hs_common_pci_device_deinit(&dev0);
    hs_common_pci_device_deinit(&dev2);
    hs_common_pci_bridge_deinit(&bridge);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
