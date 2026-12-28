#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_common_pci_bus_t bus;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_get_size() == sizeof(hs_common_pci_bus_t));
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&bus, 0, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bus.flags.initialized != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find(&bus, 0) == &bus);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find(&bus, 1) == NULL);

    hs_pci_test_ops_state_t st0, st1, st2;
    memset(&st0, 0, sizeof(st0));
    memset(&st1, 0, sizeof(st1));
    memset(&st2, 0, sizeof(st2));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st0, NULL, NULL, NULL, NULL);
    hs_common_pci_device_t dev0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev0, &cfg) == HS_COMMON_PCI_OK);
    cfg.usr = &st1;
    hs_common_pci_device_t dev1;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev1, &cfg) == HS_COMMON_PCI_OK);
    cfg.usr = &st2;
    hs_common_pci_device_t dev2;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev2, &cfg) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bus, 0x08, &dev0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(dev0.bus == &bus && dev0.devfn == 0x08 && dev0.flags.attached != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bus, 0x08, &dev1) == HS_COMMON_PCI_ERR_BUSY);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bus, 0x10, &dev1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find_device(&bus, 0x08) == &dev0);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find_device(&bus, 0x10) == &dev1);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find_device(&bus, 0x18) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bus, 0x20, &dev0) == HS_COMMON_PCI_ERR_STATE);

    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 0, 0x08, 0x00, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_write(&bus, 0, 0x08, 0x0c, 1, 0x40u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 0, 0x08, 0x0c, 1, &v) == HS_COMMON_PCI_OK && v == 0x40u);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 0, 0x18, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 5, 0x08, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 0, 0x08, 0x100, 4, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 0, 0x08, 0x01, 2, &v) == HS_COMMON_PCI_ERR_ALIGN);

    HS_PCI_TEST_CHECK(hs_common_pci_bus_loop(&bus) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st0.loop_calls == 1 && st1.loop_calls == 1);
    st1.fail_loop = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_loop(&bus) == HS_COMMON_PCI_ERR_IO);
    st1.fail_loop = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_reset(&bus) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st0.reset_calls == 1 && st1.reset_calls == 1);

    hs_common_pci_bus_t child;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&child, 1, NULL) == HS_COMMON_PCI_OK);
    child.subordinate_bus = 3;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&child, 0x08, &dev2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_child(&bus, &child, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find(&bus, 1) == &child);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find(&bus, 3) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find(&bus, 4) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 1, 0x08, 0x00, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 2, 0x08, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_loop(&bus) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st2.loop_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_reset(&bus) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st2.reset_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_child(&bus, &child, NULL) == HS_COMMON_PCI_ERR_BUSY);
    hs_common_pci_bus_t bus2;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&bus2, 2, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_child(&bus2, &child, NULL) == HS_COMMON_PCI_ERR_BUSY);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_child(&child, &bus, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_child(&bus, &child) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find(&bus, 1) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_child(&bus2, &child, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_child(&bus2, &child) == HS_COMMON_PCI_OK);
    hs_common_pci_bus_deinit(&bus2);

    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_device(&bus, 0x08) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(dev0.flags.attached == 0 && dev0.bus == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find_device(&bus, 0x08) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_device(&bus, 0x08) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_config_read(&bus, 0, 0x08, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    hs_common_pci_bus_deinit(&bus);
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
