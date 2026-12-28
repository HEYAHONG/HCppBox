#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_common_pci_host_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.root_bus_num = 0;
    hcfg.flags.ecam = 1;
    hcfg.ecam_base = 0x30000000ull;
    hcfg.ecam_size = 0x300000ull;
    hcfg.ecam_start_bus = 0;
    hcfg.ecam_bus_count = 2;
    hs_common_pci_host_t host;
    HS_PCI_TEST_CHECK(hs_common_pci_host_get_size() == sizeof(hs_common_pci_host_t));
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_OK);
    hs_common_pci_bus_t *root = hs_common_pci_host_root_bus_get(&host);
    HS_PCI_TEST_CHECK(root != NULL && root == &host.root_bus);
    HS_PCI_TEST_CHECK(root->bus_num == 0 && root->subordinate_bus == 255 && root->flags.express != 0);

    hs_pci_test_ops_state_t st0, st1, st2;
    memset(&st0, 0, sizeof(st0));
    memset(&st1, 0, sizeof(st1));
    memset(&st2, 0, sizeof(st2));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st0, NULL, NULL, NULL, NULL);
    cfg.config_size = HS_COMMON_PCI_CFG_SPACE_EXP_SIZE;
    hs_common_pci_device_t dev0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev0, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_writable_set(&dev0, 0x200, 4, true) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x08, &dev0) == HS_COMMON_PCI_OK);
    hs_pci_test_device_cfg_init(&cfg, &st1, NULL, NULL, NULL, NULL);
    hs_common_pci_device_t dev1;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev1, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x10, &dev1) == HS_COMMON_PCI_OK);
    hs_pci_test_device_cfg_init(&cfg, &st2, NULL, NULL, NULL, NULL);
    hs_common_pci_device_t dev2;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev2, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_bus_t child;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&child, 1, NULL) == HS_COMMON_PCI_OK);
    child.subordinate_bus = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&child, 0x08, &dev2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_child(root, &child, NULL) == HS_COMMON_PCI_OK);

    uint64_t base = 0x30000000ull;
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x8000ull, 4, &v) == HS_COMMON_PCI_OK && v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x8002ull, 2, &v) == HS_COMMON_PCI_OK && v == 0x5678u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x8008ull, 1, &v) == HS_COMMON_PCI_OK && v == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_write(&host, base + 0x800cull, 1, 0x80) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x800cull, 1, &v) == HS_COMMON_PCI_OK && v == 0x80);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_write(&host, base + 0x8200ull, 4, 0xdeadbeefu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x8200ull, 4, &v) == HS_COMMON_PCI_OK && v == 0xdeadbeefu);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x10000ull, 4, &v) == HS_COMMON_PCI_OK && v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x10100ull, 4, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_write(&host, base + 0x10100ull, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x18000ull, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x100000ull + 0x8000ull, 4, &v) == HS_COMMON_PCI_OK && v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x200000ull, 4, &v) == HS_COMMON_PCI_ERR_RANGE && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x8000ull, 3, &v) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x8001ull, 2, &v) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base - 4u, 4, &v) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, base + 0x300000ull, 4, &v) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_write(&host, base + 0x200000ull, 4, 0) == HS_COMMON_PCI_ERR_RANGE);

    HS_PCI_TEST_CHECK(hs_common_pci_host_loop(&host) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st0.loop_calls == 1 && st1.loop_calls == 1 && st2.loop_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_host_reset(&host) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st0.reset_calls == 1 && st1.reset_calls == 1 && st2.reset_calls == 1);
    hs_common_pci_host_deinit(&host);

    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.ecam_base = 0x30000000ull;
    hcfg.ecam_size = 0x100000ull;
    hcfg.ecam_bus_count = 1;
    hcfg.flags.ecam = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_ecam_read(&host, 0x30000000ull, 4, &v) == HS_COMMON_PCI_ERR_RANGE);
    hs_common_pci_host_deinit(&host);

    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.flags.ecam = 1;
    hcfg.ecam_base = 0x30000100ull;
    hcfg.ecam_size = 0x100000ull;
    hcfg.ecam_bus_count = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hcfg.ecam_base = 0x30000000ull;
    hcfg.ecam_size = 0x80000ull;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hcfg.ecam_size = 0x100000ull;
    hcfg.ecam_bus_count = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hcfg.ecam_bus_count = 2;
    hcfg.ecam_start_bus = 255;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hs_common_pci_bus_deinit(root);
    hs_common_pci_bus_deinit(&child);
    hs_common_pci_device_deinit(&dev0);
    hs_common_pci_device_deinit(&dev1);
    hs_common_pci_device_deinit(&dev2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
