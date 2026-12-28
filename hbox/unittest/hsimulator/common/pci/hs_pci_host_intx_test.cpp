#include "hs_pci_test_common.h"

static uint8_t test_irq_map(void *usr, hs_common_pci_bus_t *bus,
        hs_common_pci_device_t *dev, uint8_t pin_index)
{
    (void)usr;
    (void)bus;
    (void)dev;
    (void)pin_index;
    return 3;
}

typedef struct test_bus_intx
{
    uint32_t calls;
    uint32_t pin_index;
    uint32_t level;
} test_bus_intx_t;

static void test_bus_intx_cb(void *usr, hs_common_pci_bus_t *bus,
        hs_common_pci_device_t *dev, uint8_t pin_index, bool level)
{
    (void)bus;
    (void)dev;
    test_bus_intx_t *r = (test_bus_intx_t *)usr;
    r->calls++;
    r->pin_index = pin_index;
    r->level = level ? 1u : 0u;
}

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

    static hs_pci_test_ops_state_t st[5];
    static hs_common_pci_device_t dev[5];
    memset(st, 0, sizeof(st));
    for(uint32_t i = 0; i < 5; i++)
    {
        hs_common_pci_device_config_t cfg;
        hs_pci_test_device_cfg_init(&cfg, &st[i], NULL, NULL, NULL, NULL);
        if(i == 2)
        {
            cfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTB;
        }
        HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev[i], &cfg) == HS_COMMON_PCI_OK);
    }
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x08, &dev[0]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x10, &dev[1]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(root, 0x18, &dev[2]) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 1 && hirq.line == 1 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hirq.rises[1] == 1 && hirq.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 2 && hirq.line == 1 && hirq.level == 0 && hirq.falls[1] == 1);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[1], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 3 && hirq.line == 2 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[2], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 4 && hirq.line == 0 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev[1], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 5 && hirq.line == 2 && hirq.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_intx_level_get(&dev[2]));
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev[2], 0) == HS_COMMON_PCI_OK);

    host.irq_map = test_irq_map;
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 7 && hirq.line == 3 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 8 && hirq.line == 3 && hirq.level == 0);
    host.irq_map = NULL;

    hs_common_pci_bridge_config_t bcfg;
    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.type = HS_COMMON_PCI_BRIDGE_TYPE_PCI;
    bcfg.secondary_bus = 1;
    bcfg.subordinate_bus = 1;
    hs_common_pci_bridge_t bridge;
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_init(&bridge, &bcfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_attach(&bridge, root, 0x20) == HS_COMMON_PCI_OK);
    hs_common_pci_device_config_t cfg3;
    hs_pci_test_device_cfg_init(&cfg3, &st[3], NULL, NULL, NULL, NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev[3], &cfg3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bridge.child_bus, 0x10, &dev[3]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[3], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 9 && hirq.line == 2 && hirq.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev[3], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls == 10 && hirq.line == 2 && hirq.level == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[0], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[3], 0) == HS_COMMON_PCI_OK);
    uint32_t calls_before_reset = hirq.calls;
    HS_PCI_TEST_CHECK(hs_common_pci_host_reset(&host) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hirq.calls >= calls_before_reset + 2u);
    HS_PCI_TEST_CHECK(hirq.falls[1] >= 2 && hirq.falls[2] >= 2);
    HS_PCI_TEST_CHECK(host.irq_levels == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_device_intx_level_get(&dev[0]));
    HS_PCI_TEST_CHECK(!hs_common_pci_device_intx_level_get(&dev[3]));
    HS_PCI_TEST_CHECK(hs_common_pci_host_loop(&host) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st[0].loop_calls == 1 && st[3].loop_calls == 1);

    test_bus_intx_t bir;
    memset(&bir, 0, sizeof(bir));
    hs_common_pci_bus_t bus;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_init(&bus, 2, NULL) == HS_COMMON_PCI_OK);
    bus.intx = test_bus_intx_cb;
    bus.intx_usr = &bir;
    HS_PCI_TEST_CHECK(hs_common_pci_bus_add_device(&bus, 0x08, &dev[4]) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[4], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bir.calls == 1 && bir.pin_index == 0 && bir.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev[4], 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bir.calls == 2 && bir.level == 0);
    hs_common_pci_bus_deinit(&bus);

    /* host_deinit 在高电平 INTx 下只回调一次下降沿 */
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev[0], 0) == HS_COMMON_PCI_OK);
    uint32_t deinit_calls_before = hirq.calls;
    uint32_t deinit_falls_before = hirq.falls[1];
    hs_common_pci_host_deinit(&host);
    HS_PCI_TEST_CHECK(hirq.calls == deinit_calls_before + 1u);
    HS_PCI_TEST_CHECK(hirq.falls[1] == deinit_falls_before + 1u);
    hs_common_pci_bus_deinit(root);
    hs_common_pci_bridge_deinit(&bridge);
    for(uint32_t i = 0; i < 5; i++)
    {
        hs_common_pci_device_deinit(&dev[i]);
    }
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
