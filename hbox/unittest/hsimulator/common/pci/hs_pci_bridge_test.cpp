#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_common_pci_bridge_config_t bcfg;
    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.type = HS_COMMON_PCI_BRIDGE_TYPE_PCI;
    bcfg.secondary_bus = 1;
    bcfg.subordinate_bus = 3;
    hs_common_pci_bridge_t bridge;
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_get_size() == sizeof(hs_common_pci_bridge_t));
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_init(&bridge, &bcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bridge.flags.initialized != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_child_bus_get(&bridge) == &bridge.child_bus);
    HS_PCI_TEST_CHECK(bridge.child_bus.bus_num == 1 && bridge.child_bus.subordinate_bus == 3);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&bridge.ep.dev, 0x08, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x06040000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&bridge.ep.dev, 0x0e, 1, &v) == HS_COMMON_PCI_OK && v == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&bridge.ep.dev, 0x18, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x00030100u);
    uint8_t capoff = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&bridge.ep.dev, HS_COMMON_PCI_CAP_ID_PCIE, &capoff) == HS_COMMON_PCI_ERR_NOT_FOUND);

    hs_common_pci_bus_t root;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&root, 0, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_attach(&bridge, &root, 0x08) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find_device(&root, 0x08) == &bridge.ep.dev);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&bridge.ep.dev, 0x18, 1, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_attach(&bridge, &root, 0x10) == HS_COMMON_PCI_ERR_STATE);

    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_common_pci_device_config_t dcfg;
    hs_pci_test_device_cfg_init(&dcfg, &st, NULL, NULL, NULL, NULL);
    hs_common_pci_device_t child_dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&child_dev, &dcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&child_dev, 0, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&child_dev, 1, 0x1000, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bridge.child_bus, 0x10, &child_dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&root, 1, 0x10, 0x00, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x56781234u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x19, 1, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bridge.child_bus.bus_num == 2);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&root, 2, 0x10, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&root, 1, 0x10, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x19, 1, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x1a, 1, 4) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bridge.child_bus.subordinate_bus == 4);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&child_dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&child_dev, 0x10, 4, 0x10000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&child_dev, 0x14, 4, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x20, 2, 0x1000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x22, 2, 0x1001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x24, 2, 0x2000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x26, 2, 0x2001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bridge.mem_base == 0x10000000ull && bridge.mem_limit == 0x100fffffull);
    HS_PCI_TEST_CHECK(bridge.pref_base == 0x20000000ull && bridge.pref_limit == 0x200fffffull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    uint64_t mv = 0;
    st.bar_read_value = 0x3000;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_mmio_read(&root, 0x10000010u, 4, &mv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mv == 0x3010u);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_mmio_write(&root, 0x10000010u, 4, 0x55667788u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.last_bar_write_data == 0x55667788u);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_mmio_read(&root, 0x20000020u, 4, &mv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mv == 0x3020u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x04, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_mmio_read(&root, 0x10000010u, 4, &mv) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);

    uint32_t reset_before = st.reset_calls;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x3e, 2, 0x0040) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.reset_calls == reset_before + 1u);
    HS_PCI_TEST_CHECK(bridge.flags.secondary_reset_active != 0);
    HS_PCI_TEST_CHECK(bridge.flags.secondary_reset_pending == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&root, 1, 0x10, 0x04, 2, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&bridge.ep.dev, 0x3e, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bridge.flags.secondary_reset_active == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_bridge_detach(&bridge) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find_device(&root, 0x08) == NULL);
    HS_PCI_TEST_CHECK(bridge.child_bus.host == NULL);
    hs_common_pci_bus_deinit(&root);
    hs_common_pci_bus_deinit(&bridge.child_bus);
    hs_common_pci_device_deinit(&child_dev);
    hs_common_pci_bridge_deinit(&bridge);

    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.type = HS_COMMON_PCI_BRIDGE_TYPE_PCIE_ROOT_PORT;
    bcfg.secondary_bus = 1;
    bcfg.subordinate_bus = 1;
    bcfg.pcie_cfg.slot_implemented = 1;
    hs_common_pci_bridge_t rp;
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_init(&rp, &bcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(rp.child_bus.flags.express != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&rp.ep.dev, HS_COMMON_PCI_CAP_ID_PCIE, &capoff) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(capoff == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&rp.ep.dev, 0x42, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x0142u);
    hs_common_pci_bridge_deinit(&rp);

    bcfg.type = (hs_common_pci_bridge_type_t)99;
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_init(&rp, &bcfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
