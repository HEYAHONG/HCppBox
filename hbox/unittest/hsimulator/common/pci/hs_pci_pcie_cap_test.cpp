#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, NULL, NULL, NULL);
    cfg.config_size = HS_COMMON_PCI_CFG_SPACE_EXP_SIZE;
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_pcie_config_t pcfg;
    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.port_type = HS_COMMON_PCI_PCIE_TYPE_ROOT_PORT;
    pcfg.slot_implemented = 1;
    pcfg.device_cap = 0x12345678u;
    pcfg.device_ctl = 0x0040;
    pcfg.device_ctl_wmask = 0x00ff;
    pcfg.link_cap = 0x00000022u;
    pcfg.slot_cap = 0x11223344u;
    pcfg.slot_ctl = 0x1234;
    pcfg.slot_ctl_wmask = 0xffff;
    pcfg.root_ctl = 0x0005;
    pcfg.root_ctl_wmask = 0x0007;
    pcfg.root_cap = 0x0003;
    pcfg.root_status = 0x80000001u;
    pcfg.device_cap2 = 0x0000000fu;
    pcfg.device_ctl2 = 0x0001;
    pcfg.device_ctl2_wmask = 0x0001;
    pcfg.device_status2 = 0x0002;
    pcfg.link_cap2 = 0x00000003u;
    pcfg.link_ctl2 = 0x0002;
    pcfg.link_ctl2_wmask = 0x0003;
    pcfg.link_status2 = 0x0001;
    uint8_t off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_pcie_init(&dev, &pcfg, &off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(off == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_pcie_init(&dev, &pcfg, &off) == HS_COMMON_PCI_ERR_STATE);
    uint8_t found = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&dev, HS_COMMON_PCI_CAP_ID_PCIE, &found) == HS_COMMON_PCI_OK && found == 0x40);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x34, 1, &v) == HS_COMMON_PCI_OK && v == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x42, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x0142u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x44, 4, &v) == HS_COMMON_PCI_OK && v == 0x12345678u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x48, 2, &v) == HS_COMMON_PCI_OK && v == 0x0040u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x48, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x48, 2, &v) == HS_COMMON_PCI_OK && v == 0x00ffu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x48, 2, 0x0001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x48, 2, &v) == HS_COMMON_PCI_OK && v == 0x0001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x4c, 4, &v) == HS_COMMON_PCI_OK && v == 0x22u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x50, 2, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x50, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x50, 2, &v) == HS_COMMON_PCI_OK && v == 0x07ffu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x52, 2, &v) == HS_COMMON_PCI_OK && v == 0x3022u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x54, 4, &v) == HS_COMMON_PCI_OK && v == 0x11223344u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x58, 2, &v) == HS_COMMON_PCI_OK && v == 0x1234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x58, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x58, 2, &v) == HS_COMMON_PCI_OK && v == 0xffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x5c, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x5c, 2, &v) == HS_COMMON_PCI_OK && v == 0x0007u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x5e, 2, &v) == HS_COMMON_PCI_OK && v == 0x0003u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x60, 4, &v) == HS_COMMON_PCI_OK && v == 0x80000001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x64, 4, &v) == HS_COMMON_PCI_OK && v == 0x0000000fu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x68, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x68, 2, &v) == HS_COMMON_PCI_OK && v == 0x0001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x6c, 4, &v) == HS_COMMON_PCI_OK && v == 0x00000003u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x70, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x70, 2, &v) == HS_COMMON_PCI_OK && v == 0x0003u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x44, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x44, 4, &v) == HS_COMMON_PCI_OK && v == 0x12345678u);
    hs_common_pci_device_deinit(&dev);

    memset(&st, 0, sizeof(st));
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, NULL, NULL, NULL);
    cfg.config_size = HS_COMMON_PCI_CFG_SPACE_EXP_SIZE;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    memset(&pcfg, 0, sizeof(pcfg));
    HS_PCI_TEST_CHECK(hs_common_pci_pcie_init(&dev, &pcfg, &off) == HS_COMMON_PCI_OK && off == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x42, 2, &v) == HS_COMMON_PCI_OK && v == 0x0002u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x4c, 4, &v) == HS_COMMON_PCI_OK && v == 0x00100011u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x52, 2, &v) == HS_COMMON_PCI_OK && v == 0x3011u);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
