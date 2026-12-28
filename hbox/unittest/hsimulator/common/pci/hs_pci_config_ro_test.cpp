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
    HS_PCI_TEST_CHECK(hs_common_pci_device_get_size() == sizeof(hs_common_pci_device_t));
    HS_PCI_TEST_CHECK(st.init_calls == 1);

    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x00, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x08, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x0c000001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x0e, 1, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xffu) == HS_COMMON_PCI_HEADER_TYPE_0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x2c, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x9abc1234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x34, 1, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xffu) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x3c, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & 0xffffu) == (HS_COMMON_PCI_INTERRUPT_PIN_INTA << 8));

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x00, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x08, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x0e, 1, 0xffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x2c, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x34, 1, 0xffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x3d, 1, 0xffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x56781234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x0c000001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x0e, 1, &v) == HS_COMMON_PCI_OK && (v & 0xffu) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x2c, 4, &v) == HS_COMMON_PCI_OK && v == 0x9abc1234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x34, 1, &v) == HS_COMMON_PCI_OK && (v & 0xffu) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x3c, 4, &v) == HS_COMMON_PCI_OK && (v & 0xffffu) == 0x0100u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x0c, 1, 0x80u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x0d, 1, 0x20u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x3c, 1, 0x0bu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x0c, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x00002080u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x3c, 1, &v) == HS_COMMON_PCI_OK && v == 0x0bu);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x01, 2, &v) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x00, 3, &v) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x01, 2, 0x1234) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x100, 4, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x100, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x100, 4, &v) == HS_COMMON_PCI_OK && v == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x1000, 4, &v) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x1000, 4, 0) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0xffffffffu, 1, &v) == HS_COMMON_PCI_ERR_RANGE && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0xffffffffu, 1, 0x12) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0xfffffffeu, 2, &v) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0xfffffffcu, 4, 0) == HS_COMMON_PCI_ERR_RANGE);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_writable_set(&dev, 0x80, 4, true) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x80, 4, 0x11223344u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x80, 4, &v) == HS_COMMON_PCI_OK && v == 0x11223344u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_writable_set(&dev, 0x80, 4, false) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x80, 4, 0x55667788u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x80, 4, &v) == HS_COMMON_PCI_OK && v == 0x11223344u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_writable_set(&dev, 0xff, 2, true) == HS_COMMON_PCI_ERR_RANGE);

    st.override_read = 1;
    st.override_read_value = 0xdeadbeefu;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0xdeadbeefu);
    st.override_read = 0;
    uint32_t cfg_write_calls_before = st.config_write_calls;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x84, 4, 0x12345678u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(st.config_write_calls == cfg_write_calls_before + 1u);
    HS_PCI_TEST_CHECK(st.last_config_offset == 0x84 && st.last_config_width == 4);
    HS_PCI_TEST_CHECK(st.last_config_write_data == 0x12345678u);
    hs_common_pci_device_deinit(&dev);
    HS_PCI_TEST_CHECK(st.deinit_calls == 1);

    memset(&st, 0, sizeof(st));
    st.fail_init = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_ERR_IO);
    HS_PCI_TEST_CHECK(st.init_calls == 1 && st.deinit_calls == 1);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
