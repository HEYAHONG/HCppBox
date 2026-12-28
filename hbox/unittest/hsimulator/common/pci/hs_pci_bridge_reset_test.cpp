#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_common_pci_bridge_config_t bcfg;
    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.type = HS_COMMON_PCI_BRIDGE_TYPE_PCI;
    bcfg.secondary_bus = 1;
    bcfg.subordinate_bus = 1;
    bcfg.lock = hs_pci_test_lock_get(&lock);
    hs_common_pci_bridge_t bridge;
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_init(&bridge, &bcfg) == HS_COMMON_PCI_OK);
    hs_common_pci_bus_t root;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&root, 0, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_attach(&bridge, &root, 0x08) == HS_COMMON_PCI_OK);

    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, &lock, NULL, NULL);
    hs_common_pci_device_t child;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&child, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bridge.child_bus, 0x10, &child) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&child, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);

    uint32_t resets_before = st.reset_calls;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x3e, 2, 0x0040) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.reset_calls == resets_before + 1u);
    HS_PCI_TEST_CHECK(bridge.flags.secondary_reset_active != 0);
    HS_PCI_TEST_CHECK(bridge.flags.secondary_reset_pending == 0);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.max_depth == 1);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&child, 0x04, 2, &v) == HS_COMMON_PCI_OK && v == 0);

    /* 清除 bit6 不应再次复位 */
    resets_before = st.reset_calls;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x3e, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_loop(&bridge) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.reset_calls == resets_before);

    /* 桥 reset 清除 Bridge Control/Secondary Status */
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x3e, 2, 0x0003) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(&bridge.ep.dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&bridge.ep.dev, 0x3e, 2, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&bridge.ep.dev, 0x1e, 2, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(bridge.flags.secondary_reset_active == 0 && bridge.flags.secondary_reset_pending == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_loop(&bridge) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    hs_common_pci_bridge_deinit(&bridge);
    hs_common_pci_bus_deinit(&root);
    hs_common_pci_device_deinit(&child);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
