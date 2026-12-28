#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, &mem, &lock, &msi, &intx);
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_msi_config_t mcfg;
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.vector_count = 4;
    mcfg.maskable = 1;
    uint8_t off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(&dev, &mcfg, &off) == HS_COMMON_PCI_OK && off == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(&dev, &mcfg, &off) == HS_COMMON_PCI_ERR_STATE);
    HS_PCI_TEST_CHECK(!hs_common_pci_msi_enabled(&dev));
    HS_PCI_TEST_CHECK(dev.config[0x40] == HS_COMMON_PCI_CAP_ID_MSI);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x42, 2, &v) == HS_COMMON_PCI_OK && v == 0x0034u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x42, 2, &v) == HS_COMMON_PCI_OK && v == 0x0235u);
    HS_PCI_TEST_CHECK(hs_common_pci_msi_enabled(&dev));
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x44, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x48, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x4c, 2, 0x1234u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x50, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x4c, 4, &v) == HS_COMMON_PCI_OK && v == 0x1234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x54, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee00000ull && msi.last_data == 0x1236u);
    HS_PCI_TEST_CHECK(intx.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x50, 4, 0x4u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0x4u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0x4u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x50, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 2 && msi.last_data == 0x1236u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 2);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0x2u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 3 && msi.last_data == 0x1235u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 4) == HS_COMMON_PCI_ERR_RANGE);
    msi.fail = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_ERR_IO);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0x1u);
    msi.fail = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(!hs_common_pci_msi_enabled(&dev));
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_lower(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    hs_common_pci_device_deinit(&dev);

    memset(&st, 0, sizeof(st));
    hs_pci_test_device_cfg_init(&cfg, &st, &mem, NULL, NULL, NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    memset(&mcfg, 0, sizeof(mcfg));
    mcfg.vector_count = 2;
    mcfg.maskable = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(&dev, &mcfg, &off) == HS_COMMON_PCI_OK && off == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x42, 2, &v) == HS_COMMON_PCI_OK && v == 0x0012u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0x0001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x44, 4, 0xfee01000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x48, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x4c, 2, 0x1234u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    hs_pci_test_mem_init(&mem);
    cfg.mem = hs_pci_test_mem_guest(&mem);
    /* 设备内保存的是初始化时的 mem 副本，重新初始化一个设备验证回退路径 */
    hs_common_pci_device_deinit(&dev);
    hs_pci_test_device_cfg_init(&cfg, &st, &mem, NULL, NULL, NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_msi_init(&dev, &mcfg, &off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x42, 2, 0x0001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x44, 4, 0x1000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x48, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x4c, 2, 0x1234u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x04, 2, HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_irq_raise(&dev, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mem.last_write_addr == 0x1000ull && mem.last_write_value == 0x1234u);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
