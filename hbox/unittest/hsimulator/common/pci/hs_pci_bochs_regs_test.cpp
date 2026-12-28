#include "hs_pci_test_common.h"

static uint8_t g_vram[0x10000];
static hs_common_pci_bochs_display_t g_disp;

static bool run(void)
{
    memset(g_vram, 0x5a, sizeof(g_vram));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_common_pci_bochs_display_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.vram = g_vram;
    cfg.vram_size = sizeof(g_vram);
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_get_size() == sizeof(hs_common_pci_bochs_display_t));
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(&g_disp, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_bochs_display_device_get(&g_disp);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x11111234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x03800002u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0) && hs_common_pci_bar_present(dev, 2));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == 0x10000);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 2) == 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0xffff0008u);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 2, 0x30000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x500, 2, &bv) == HS_COMMON_PCI_OK && bv == 0xb0c5u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x514, 2, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x502, 2, &bv) == HS_COMMON_PCI_OK && bv == 640);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x504, 2, &bv) == HS_COMMON_PCI_OK && bv == 480);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x506, 2, &bv) == HS_COMMON_PCI_OK && bv == 32);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x502, 2, 800) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x502, 2, &bv) == HS_COMMON_PCI_OK && bv == 800);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x502, 2, 1024) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x502, 2, &bv) == HS_COMMON_PCI_OK && bv == 800);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 0xffff) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x508, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x00e3u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50a, 2, 0x1234) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x50a, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x1234);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x500, 1, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x500, 4, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x501, 2, &bv) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x516, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x600, 4, &bv) == HS_COMMON_PCI_OK && bv == 8);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x604, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x1e1e1e1eu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x604, 4, 0xbebebebeu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x604, 4, &bv) == HS_COMMON_PCI_OK && bv == 0xbebebebeu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x604, 4, 0x12345678u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x604, 4, &bv) == HS_COMMON_PCI_OK && bv == 0xbebebebeu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x600, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x600, 4, &bv) == HS_COMMON_PCI_OK && bv == 8);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x600, 2, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x700, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x502, 2, &bv) == HS_COMMON_PCI_OK && bv == 640);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x508, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x604, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x1e1e1e1eu);
    hs_common_pci_bochs_display_deinit(&g_disp);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
