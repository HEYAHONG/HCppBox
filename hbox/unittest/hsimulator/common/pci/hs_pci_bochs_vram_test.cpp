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
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(&g_disp, &cfg) == HS_COMMON_PCI_OK);
    for(size_t i = 0; i < sizeof(g_vram); i++)
    {
        HS_PCI_TEST_CHECK(g_vram[i] == 0x5a);
    }
    hs_common_pci_device_t *dev = hs_common_pci_bochs_display_device_get(&g_disp);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 2, 0x30000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x10, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x5a);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x10, 1, 0x11) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x12, 2, 0x3322) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0x77665544u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x18, 8, 0x0123456789abcdefull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vram[0x10] == 0x11 && g_vram[0x12] == 0x22 && g_vram[0x13] == 0x33);
    HS_PCI_TEST_CHECK(g_vram[0x14] == 0x44 && g_vram[0x17] == 0x77);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x10, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x11);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x12, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x3322);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x77665544u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x18, 8, &bv) == HS_COMMON_PCI_OK && bv == 0x0123456789abcdefull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0xffff, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x5a);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x10000, 1, &bv) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0xfffc, 4, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0xfff8, 8, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0xfffe, 2, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x514, 2, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_loop(&g_disp) == HS_COMMON_PCI_OK);
    hs_common_pci_bochs_display_deinit(&g_disp);
    for(size_t i = 0; i < sizeof(g_vram); i++)
    {
        if(i < 0x10 || i > 0x1f)
        {
            HS_PCI_TEST_CHECK(g_vram[i] == 0x5a);
        }
    }
    hs_common_pci_bochs_display_deinit(&g_disp);

    hs_common_pci_bochs_display_config_t bad = cfg;
    bad.vram = NULL;
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(&g_disp, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    bad.vram = g_vram;
    bad.vram_size = 0x10001;
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(&g_disp, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    bad.vram_size = 0x8000;
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(&g_disp, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    bad.vram_size = 0x20000000;
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(&g_disp, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(NULL, &cfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
