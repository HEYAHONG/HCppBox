#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_endpoint_config_t ecfg;
    memset(&ecfg, 0, sizeof(ecfg));
    ecfg.ops = &hs_pci_test_device_ops;
    ecfg.usr = &st;
    ecfg.mem = hs_pci_test_mem_guest(&mem);
    ecfg.lock = hs_pci_test_lock_get(&lock);
    ecfg.msi_send = hs_pci_test_msi_cb;
    ecfg.msi_usr = &msi;
    ecfg.intx = hs_pci_test_intx_cb;
    ecfg.intx_usr = &intx;
    ecfg.config_size = 0;
    ecfg.vendor_id = 0;
    ecfg.device_id = 0x1111;
    ecfg.revision = 2;
    ecfg.class_code = 0x0c;
    ecfg.subclass = 0x03;
    ecfg.prog_if = 0x30;
    ecfg.interrupt_pin = 0;
    hs_common_pci_endpoint_t ep;
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_get_size() == sizeof(hs_common_pci_endpoint_t));
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_init(&ep, &ecfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_endpoint_device_get(&ep);
    HS_PCI_TEST_CHECK(dev == &ep.dev);
    HS_PCI_TEST_CHECK(st.init_calls == 1);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x11114853u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x0c033002u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x3c, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xffffu) == 0x0100u);
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_loop(&ep) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.loop_calls == 1);
    st.fail_loop = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_loop(&ep) == HS_COMMON_PCI_ERR_IO);
    st.fail_loop = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.reset_calls == 1);
    hs_common_pci_endpoint_deinit(&ep);
    HS_PCI_TEST_CHECK(st.deinit_calls == 1);
    hs_common_pci_endpoint_deinit(&ep);
    HS_PCI_TEST_CHECK(st.deinit_calls == 1);

    memset(&st, 0, sizeof(st));
    hs_common_pci_pcie_config_t pcfg;
    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.port_type = HS_COMMON_PCI_PCIE_TYPE_ENDPOINT;
    ecfg.pcie = 1;
    ecfg.pcie_cfg = &pcfg;
    ecfg.config_size = HS_COMMON_PCI_CFG_SPACE_EXP_SIZE;
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_init(&ep, &ecfg) == HS_COMMON_PCI_OK);
    uint8_t found = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&ep.dev, HS_COMMON_PCI_CAP_ID_PCIE, &found) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(found == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&ep.dev, 0x42, 2, &v) == HS_COMMON_PCI_OK && v == 0x0002u);
    hs_common_pci_endpoint_deinit(&ep);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
