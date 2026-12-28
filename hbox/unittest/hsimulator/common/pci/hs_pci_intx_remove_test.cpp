#include "hs_pci_test_common.h"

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

    static hs_pci_test_ops_state_t st[4];
    static hs_common_pci_device_t dev[4];
    memset(st, 0, sizeof(st));
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_common_pci_device_config_t cfg;
        hs_pci_test_device_cfg_init(&cfg, &st[i], NULL, NULL, NULL, NULL);
        HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev[i], &cfg) == HS_COMMON_PCI_OK);
    }
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x08, &dev[0]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x10, &dev[1]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x00, &dev[2]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x18, &dev[3]) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[1], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(host.irq_levels == 0x06u);
    uint32_t calls = hirq.calls;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_device(root, 0x08) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == calls + 1u && hirq.line == 1 && hirq.level == 0);
    HS_PCI_TEST_CHECK(host.irq_levels == 0x04u);
    HS_PCI_TEST_CHECK(dev[0].flags.attached == 0 && dev[0].bus == NULL);

    /* line0 已占用时移除 slot2 设备不应影响 line0 */
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[2], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(host.irq_levels == 0x05u);
    calls = hirq.calls;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_device(root, 0x10) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == calls + 1u && hirq.line == 2 && hirq.level == 0);
    HS_PCI_TEST_CHECK(host.irq_levels == 0x01u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev[2], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(host.irq_levels == 0);

    /* deinit 已挂载且带高电平 INTx 的设备应自动移除并通知下降沿 */
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[3], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(host.irq_levels == 0x08u);
    calls = hirq.calls;
    hs_common_pci_device_deinit(&dev[3]);
    HS_PCI_TEST_CHECK(hirq.calls == calls + 1u && hirq.line == 3 && hirq.level == 0);
    HS_PCI_TEST_CHECK(host.irq_levels == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_find_device(root, 0x18) == NULL);
    hs_common_pci_device_deinit(&dev[3]);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_remove_device(root, 0x00) == HS_COMMON_PCI_OK);

    /* 独立设备 deinit 时回调下降沿 */
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_ops_state_t st_standalone;
    memset(&st_standalone, 0, sizeof(st_standalone));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st_standalone, NULL, &lock, NULL, &intx);
    hs_common_pci_device_t standalone;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&standalone, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&standalone, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1);
    hs_common_pci_device_deinit(&standalone);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0 && intx.pin == 1);

    hs_common_pci_host_deinit(&host);
    hs_common_pci_device_deinit(&dev[0]);
    hs_common_pci_device_deinit(&dev[1]);
    hs_common_pci_device_deinit(&dev[2]);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
