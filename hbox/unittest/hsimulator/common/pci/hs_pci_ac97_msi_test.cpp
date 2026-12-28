#include "hs_pci_test_common.h"

static hs_common_pci_ac97_t g_ac97;

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_common_pci_ac97_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.msi_send = hs_pci_test_msi_cb;
    cfg.msi_usr = &msi;
    cfg.msi_enable = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_init(&g_ac97, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_ac97_device_get(&g_ac97);
    uint8_t msi_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &msi_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 1, 0x30000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 2, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 4, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 0x0c, 2, 0x0055) == HS_COMMON_PCI_OK);

    for(uint32_t i = 0; i < 16u; i++)
    {
        hs_pci_test_mem_buf[0x2000 + i] = (uint8_t)(0x30 + i);
    }
    hs_pci_test_mem_write_u32(0x1000, 0x2000);
    hs_pci_test_mem_write_u32(0x1004, 8u | HS_COMMON_PCI_AC97_BD_IOC);
    uint64_t bv = 0;
    uint32_t cfgv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x10, 4, 0x1000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x15, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1,
            HS_COMMON_PCI_AC97_CR_RPBM | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee00000ull && msi.last_data == 0x55u);
    HS_PCI_TEST_CHECK(intx.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x06, 2, &cfgv) == HS_COMMON_PCI_OK &&
            (cfgv & HS_COMMON_PCI_STATUS_INTERRUPT) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x16, 2,
            HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && intx.calls == 0);
    hs_common_pci_ac97_deinit(&g_ac97);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
