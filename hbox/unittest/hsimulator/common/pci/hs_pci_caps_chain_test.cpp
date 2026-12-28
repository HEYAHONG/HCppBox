#include "hs_pci_test_common.h"

static uint32_t cap_hook_read_calls;
static uint32_t cap_hook_write_calls;
static uint32_t cap_hook_read(hs_common_pci_device_t *dev, uint32_t offset,
        uint8_t width, uint32_t raw)
{
    (void)dev;
    (void)offset;
    (void)width;
    cap_hook_read_calls++;
    return raw + 1u;
}

static void cap_hook_write(hs_common_pci_device_t *dev, uint32_t offset,
        uint8_t width, uint32_t data)
{
    (void)dev;
    (void)offset;
    (void)width;
    (void)data;
    cap_hook_write_calls++;
}

static bool run(void)
{
    hs_pci_test_ops_state_t st;
    memset(&st, 0, sizeof(st));
    hs_common_pci_device_config_t cfg;
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, NULL, NULL, NULL);
    cfg.config_size = HS_COMMON_PCI_CFG_SPACE_EXP_SIZE;
    hs_common_pci_device_t dev;
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);

    uint8_t off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_add(&dev, 0x01, 4, &off) == HS_COMMON_PCI_OK && off == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_add(&dev, 0x02, 8, &off) == HS_COMMON_PCI_OK && off == 0x44);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_add(&dev, 0x03, 5, &off) == HS_COMMON_PCI_OK && off == 0x4c);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_add(&dev, 0x02, 4, &off) == HS_COMMON_PCI_ERR_STATE);
    HS_PCI_TEST_CHECK(dev.config[0x40] == 0x01 && dev.config[0x41] == 0x44);
    HS_PCI_TEST_CHECK(dev.config[0x44] == 0x02 && dev.config[0x45] == 0x4c);
    HS_PCI_TEST_CHECK(dev.config[0x4c] == 0x03 && dev.config[0x4d] == 0x00);
    HS_PCI_TEST_CHECK(dev.config[0x34] == 0x40);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x06, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((v & HS_COMMON_PCI_STATUS_CAP_LIST) != 0);
    uint8_t found = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&dev, 0x02, &found) == HS_COMMON_PCI_OK && found == 0x44);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&dev, 0x03, &found) == HS_COMMON_PCI_OK && found == 0x4c);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(&dev, 0x7f, &found) == HS_COMMON_PCI_ERR_NOT_FOUND);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_writable_set(&dev, 0x48, 4, true) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_hooks_set(&dev, 0x44, cap_hook_read, cap_hook_write) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_hooks_set(&dev, 0x50, NULL, NULL) == HS_COMMON_PCI_ERR_NOT_FOUND);
    cap_hook_read_calls = 0;
    cap_hook_write_calls = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x48, 4, 0x11223344u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(cap_hook_write_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x48, 4, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v == 0x11223345u);
    HS_PCI_TEST_CHECK(cap_hook_read_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x40, 2, &v) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(cap_hook_read_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x40, 1, 0xffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(dev.config[0x40] == 0x01);

    uint16_t eoff = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_add(&dev, 0x0001, 1, 8, &eoff) == HS_COMMON_PCI_OK && eoff == 0x100);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_add(&dev, 0x0002, 2, 0x10, &eoff) == HS_COMMON_PCI_OK && eoff == 0x108);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_add(&dev, 0x0002, 1, 8, &eoff) == HS_COMMON_PCI_ERR_STATE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_add(&dev, 0, 1, 8, &eoff) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_add(&dev, 0x0003, 1, 7, &eoff) == HS_COMMON_PCI_ERR_INVALID_ARG);
    uint32_t h0 = hs_common_pci_load_le32(&dev.config[0x100]);
    uint32_t h1 = hs_common_pci_load_le32(&dev.config[0x108]);
    HS_PCI_TEST_CHECK((h0 & 0xffffu) == 1 && ((h0 >> 16) & 0xf) == 1 && ((h0 >> 20) & 0xfff) == 0x108);
    HS_PCI_TEST_CHECK((h1 & 0xffffu) == 2 && ((h1 >> 16) & 0xf) == 2 && ((h1 >> 20) & 0xfff) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_find(&dev, 0x0002, &eoff) == HS_COMMON_PCI_OK && eoff == 0x108);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_find(&dev, 0x0004, &eoff) == HS_COMMON_PCI_ERR_NOT_FOUND);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x100, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_load_le32(&dev.config[0x100]) == h0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_writable_set(&dev, 0x110, 4, true) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_hooks_set(&dev, 0x108, cap_hook_read, cap_hook_write) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_hooks_set(&dev, 0x120, NULL, NULL) == HS_COMMON_PCI_ERR_NOT_FOUND);
    cap_hook_read_calls = 0;
    cap_hook_write_calls = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(&dev, 0x110, 4, 0x55667788u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(cap_hook_write_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(&dev, 0x110, 4, &v) == HS_COMMON_PCI_OK && v == 0x55667789u);
    HS_PCI_TEST_CHECK(cap_hook_read_calls == 1);
    hs_common_pci_device_deinit(&dev);

    memset(&st, 0, sizeof(st));
    hs_pci_test_device_cfg_init(&cfg, &st, NULL, NULL, NULL, NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_init(&dev, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_ext_cap_add(&dev, 0x0001, 1, 8, &eoff) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_add(&dev, 0x20, 0xc0, &off) == HS_COMMON_PCI_OK && off == 0x40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_add(&dev, 0x21, 4, &off) == HS_COMMON_PCI_ERR_FULL);
    hs_common_pci_device_deinit(&dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
