#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, &lock, NULL, NULL);
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 0, 0x100, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 1, 8, HS_COMMON_PCI_BAR_F_IO) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 2, 0x1000, HS_COMMON_PCI_BAR_F_64) == HS_COMMON_PCI_OK);

    uint64_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0, 4, &v) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(v == ~0ull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    st.bar_read_value = 0x1000;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x10, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x1010);
    HS_PCI_TEST_CHECK(st.bar_read_calls == 1 && st.last_bar_index == 0 && st.last_bar_offset == 0x10 && st.last_bar_width == 4);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0x10, 4, 0x12345678) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.bar_write_calls == 1 && st.last_bar_write_data == 0x12345678);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x20, 8, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x1020);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x02, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x1002);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x03, 1, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x03);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0, 3, &v) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x11, 2, &v) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0x100, 1, &v) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 5, 0, 1, &v) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 1, 0, 1, &v) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 3, 0, 1, &v) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 1, 0, 1, 0) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0, 1, &v) == HS_COMMON_PCI_ERR_NOT_FOUND && v == ~0ull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0, 1, 0) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0, 1, &v) == HS_COMMON_PCI_OK);

    hs_common_pci_bus_t bus;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&bus, 0, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bus, 0, &dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 4, 0x100, 0) == HS_COMMON_PCI_ERR_STATE);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_remove(&dev, 0) == HS_COMMON_PCI_ERR_STATE);
    hs_common_pci_bus_deinit(&bus);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
