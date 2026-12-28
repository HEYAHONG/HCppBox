#include "hs_pci_test_common.h"

static hs_pci_test_lock_t *g_msi_lock;
static uint32_t g_msi_depth;

static bool test_lock_msi_cb(void *usr, hs_common_pci_device_t *dev,
        uint64_t addr, uint32_t data)
{
    (void)usr;
    (void)dev;
    (void)addr;
    (void)data;
    g_msi_depth = (g_msi_lock != NULL) ? g_msi_lock->depth : 0;
    return true;
}

static bool run(void)
{
    HS_PCI_TEST_CHECK(hs_common_pci_device_get_size() == sizeof(hs_common_pci_device_t));
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_get_size() == sizeof(hs_common_pci_endpoint_t));
    HS_PCI_TEST_CHECK(hs_common_pci_bus_get_size() == sizeof(hs_common_pci_bus_t));
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_get_size() == sizeof(hs_common_pci_bridge_t));
    HS_PCI_TEST_CHECK(hs_common_pci_host_get_size() == sizeof(hs_common_pci_host_t));
    HS_PCI_TEST_CHECK(hs_common_pci_serial_get_size() == sizeof(hs_common_pci_serial_t));

    HS_PCI_TEST_CHECK(!hs_common_pci_device_intx_level_get(NULL));
    HS_PCI_TEST_CHECK(!hs_common_pci_msi_enabled(NULL));
    HS_PCI_TEST_CHECK(!hs_common_pci_msix_enabled(NULL));
    HS_PCI_TEST_CHECK(hs_common_pci_msix_entries_get(NULL) == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_bar_present(NULL, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(NULL, 0) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(NULL, 0) == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_bar_rom_enabled(NULL));
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_device_get(NULL) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_child_bus_get(NULL) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_host_root_bus_get(NULL) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_serial_uart_get(NULL) == NULL);

    hs_common_pci_device_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(NULL, &cfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(NULL, 0, 4, &v) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(NULL, 0, 4, 0) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(NULL, 0, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(NULL, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_init(NULL, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_serial_init(NULL, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_init(NULL, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(NULL, NULL, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_msix_init(NULL, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_pcie_init(NULL, NULL, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hs_common_pci_device_status_raise(NULL, 0x1000);
    hs_common_pci_device_deinit(NULL);
    hs_common_pci_endpoint_deinit(NULL);
    hs_common_pci_bus_deinit(NULL);
    hs_common_pci_bridge_deinit(NULL);
    hs_common_pci_host_deinit(NULL);
    hs_common_pci_serial_deinit(NULL);

    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_device_cfg_init(&cfg, &st, &mem, &lock, NULL, &intx);
    cfg.msi_send = test_lock_msi_cb;
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_add(&dev, 0, 0x100, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x00, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x0c, 1, 0x20) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(&dev, 0, 0, 1, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(&dev, 0, 0, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_loop(&dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(&dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    HS_PCI_TEST_CHECK(lock.lock_calls == lock.unlock_calls);

    hs_common_pci_msi_config_t mcfg;
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.vector_count = 1;
    mcfg.maskable = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(&dev, &mcfg, NULL) == HS_COMMON_PCI_OK);
    uint8_t moff = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&dev, HS_COMMON_PCI_CAP_ID_MSI, &moff) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, moff + 2, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, moff + 4, 4, 0x1000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, moff + 8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, moff + 0x0c, 2, 0x55) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    g_msi_lock = &lock;
    g_msi_depth = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_msi_depth == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, moff + 2, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    HS_PCI_TEST_CHECK(lock.lock_calls == lock.unlock_calls);
    hs_common_pci_device_deinit(&dev);
    hs_common_pci_device_deinit(&dev);

    hs_common_pci_host_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.root_bus_num = 0;
    hcfg.flags.legacy_cf8 = 1;
    hcfg.lock = hs_pci_test_lock_get(&lock);
    hs_common_pci_host_t host;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_write(&host, 0xcf8, 4, 0x80000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_legacy_io_read(&host, 0xcf8, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_loop(&host) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_host_reset(&host) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    HS_PCI_TEST_CHECK(lock.lock_calls == lock.unlock_calls);
    hs_common_pci_host_deinit(&host);
    hs_common_pci_host_deinit(&host);

    memset(&st, 0, sizeof(st));
    st.fail_loop = 1;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, NULL, NULL, NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_loop(&dev) == HS_COMMON_PCI_ERR_IO);
    hs_common_pci_bus_t bus;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&bus, 0, NULL) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bus, 0x08, &dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_loop(&bus) == HS_COMMON_PCI_ERR_IO);
    hs_common_pci_endpoint_t ep;
    hs_common_pci_endpoint_config_t ecfg;
    memset(&ecfg, 0, sizeof(ecfg));
    ecfg.ops = &hs_pci_test_device_ops;
    ecfg.usr = &st;
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_init(&ep, &ecfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_loop(&ep) == HS_COMMON_PCI_ERR_IO);
    hs_common_pci_endpoint_deinit(&ep);
    hs_common_pci_endpoint_deinit(&ep);
    hs_common_pci_bus_deinit(&bus);
    hs_common_pci_bus_deinit(&bus);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
