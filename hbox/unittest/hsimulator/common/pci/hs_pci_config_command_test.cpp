#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, &mem, &lock, NULL, &intx);
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);

    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x04, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == HS_COMMON_PCI_CMD_VALID_MASK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x04, 2, &v) == HS_COMMON_PCI_OK && v == 0);

    hs_common_pci_device_status_raise(&dev, 0xf900u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xf900u) == 0xf900u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x06, 2, 0x0800u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xf900u) == 0xf100u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x06, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xf900u) == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.pin == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & HS_COMMON_PCI_STATUS_INTERRUPT) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & HS_COMMON_PCI_STATUS_INTERRUPT) == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_INTX_DISABLE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2);
    HS_PCI_TEST_CHECK(!hs_common_pci_device_intx_level_get(&dev));
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & HS_COMMON_PCI_STATUS_INTERRUPT) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 3 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 4 && intx.level == 0);

    uint8_t cap_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_add(&dev, HS_COMMON_PCI_CAP_ID_PM, 4, &cap_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(cap_off == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & HS_COMMON_PCI_STATUS_CAP_LIST) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x34, 1, &v) == HS_COMMON_PCI_OK && v == 0x40);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
