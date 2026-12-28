#include "hs_pci_test_common.h"

static hs_pci_test_ops_state_t g_st[2];
static hs_common_pci_device_t g_dev[2];

static bool run(void)
{
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_host_irq_t hirq;
    hs_pci_test_host_irq_init(&hirq, &lock);
    hs_common_pci_host_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.root_bus_num = 0;
    hcfg.lock = hs_pci_test_lock_get(&lock);
    hcfg.irq = hs_pci_test_host_irq_cb;
    hcfg.irq_usr = &hirq;
    hs_common_pci_host_t host;
    HS_PCI_TEST_CHECK(hs_common_pci_host_init(&host, &hcfg) == HS_COMMON_PCI_OK);
    hs_common_pci_bus_t *root = hs_common_pci_host_root_bus_get(&host);
    memset(g_st, 0, sizeof(g_st));
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_pci_device_config_t cfg;
        hs_pci_test_device_cfg_init(&cfg, &g_st[i], NULL, NULL, NULL, NULL);
        HS_PCI_TEST_CHECK(hs_common_pci_device_init(&g_dev[i], &cfg) == HS_COMMON_PCI_OK);
    }
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x00, &g_dev[0]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x40, &g_dev[1]) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&g_dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 1 && hirq.line == 0 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&g_dev[1], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&g_dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 1 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&g_dev[1], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 2 && hirq.level == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&g_dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&g_dev[1], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 3 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_device(root, 0x40) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 3 && hirq.level == 1 && (host.irq_levels & 1u) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_device(root, 0x00) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 4 && hirq.level == 0 && host.irq_levels == 0);

    hs_common_pci_host_deinit(&host);
    hs_common_pci_device_deinit(&g_dev[0]);
    hs_common_pci_device_deinit(&g_dev[1]);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
