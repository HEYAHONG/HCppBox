#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_common_pci_host_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.root_bus_num = 0;
    hcfg.flags.legacy_cf8 = 1;
    hcfg.flags.ecam = 1;
    hcfg.ecam_base = 0x30000000ull;
    hcfg.ecam_size = 0x100000ull;
    hcfg.ecam_bus_count = 1;
    hs_common_pci_host_t host;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_OK);
    hs_common_pci_bus_t *root = hs_common_pci_host_root_bus_get(&host);
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, NULL, NULL, NULL);
    cfg.config_size = HS_COMMON_PCI_CFG_SPACE_EXP_SIZE;
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x10, &dev) == HS_COMMON_PCI_OK);

    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 4, 0x80001000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcf8, 4, &v) == HS_COMMON_PCI_OK && v == 0x80001000u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfc, 4, &v) == HS_COMMON_PCI_OK && v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 4, 0x80001008u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfc, 1, &v) == HS_COMMON_PCI_OK && v == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfd, 1, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfe, 2, &v) == HS_COMMON_PCI_OK && v == 0x0c00u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 4, 0x8000100cu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcfc, 1, 0x40) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, 0x30000000ull + 0x10000ull + 0x0cull, 1, &v) == HS_COMMON_PCI_OK && v == 0x40);

    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcf8, 4, &v) == HS_COMMON_PCI_OK && v == 0x80fffffcu);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 4, 0x00001000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfc, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcfc, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcf8, 2, &v) == HS_COMMON_PCI_ERR_NOT_SUPPORTED && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 2, 0) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcf9, 1, &v) == HS_COMMON_PCI_ERR_NOT_SUPPORTED && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf9, 1, 0) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xd00, 1, &v) == HS_COMMON_PCI_ERR_NOT_FOUND && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xd00, 1, 0) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfd, 2, &v) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfe, 4, &v) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfc, 3, &v) == HS_COMMON_PCI_ERR_INVALID_ARG);

    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 4, 0x80001000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_reset(&host) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcf8, 4, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcfc, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    hs_common_pci_host_deinit(&host);

    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.flags.legacy_cf8 = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcf8, 4, &v) == HS_COMMON_PCI_ERR_NOT_FOUND);
    hs_common_pci_host_deinit(&host);

    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.flags.legacy_cf8 = 1;
    hcfg.cfg_addr_port = 0xcfc;
    hcfg.cfg_data_port = 0xcfc;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_OVERLAP);
    hcfg.cfg_addr_port = 0xcf9;
    hcfg.cfg_data_port = 0xcfc;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
