#include "hs_pci_test_common.h"

static uint8_t g_vram[0x200000];
static hs_common_pci_bochs_display_t g_disp;

typedef struct test_update_state
{
    hs_pci_test_lock_t *lock;
    uint32_t calls;
    uint32_t in_lock_calls;
    hs_common_pci_bochs_display_mode_t last;
} test_update_state_t;

static void test_update_cb(void *usr, hs_common_pci_bochs_display_t *dev,
        const hs_common_pci_bochs_display_mode_t *mode)
{
    (void)dev;
    test_update_state_t *s = (test_update_state_t *)usr;
    s->calls++;
    if(s->lock != NULL && s->lock->depth != 0)
    {
        s->in_lock_calls++;
    }
    s->last = *mode;
}

static bool run(void)
{
    memset(g_vram, 0, sizeof(g_vram));
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    test_update_state_t us;
    memset(&us, 0, sizeof(us));
    us.lock = &lock;
    hs_common_pci_bochs_display_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.vram = g_vram;
    cfg.vram_size = sizeof(g_vram);
    cfg.update = test_update_cb;
    cfg.update_usr = &us;
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_init(&g_disp, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_bochs_display_device_get(&g_disp);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 2, 0x30000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);
    hs_common_pci_bochs_display_mode_t mode;
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_mode_get(&g_disp, &mode) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mode.valid == 0 && us.calls == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 1 && us.in_lock_calls == 1);
    HS_PCI_TEST_CHECK(us.last.valid == 1 && us.last.width == 640 && us.last.height == 480);
    HS_PCI_TEST_CHECK(us.last.bpp == 32 && us.last.bytepp == 4 && us.last.stride == 2560);
    HS_PCI_TEST_CHECK(us.last.virt_width == 640 && us.last.offset == 0 && us.last.size == 2560ull * 480ull);
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_mode_get(&g_disp, &mode) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mode.valid == 1 && mode.width == 640);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50c, 2, 800) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 2 && us.last.virt_width == 800 && us.last.stride == 3200);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x510, 2, 10) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 3 && us.last.x_offset == 10 && us.last.offset == 40);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x512, 2, 20) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 4 && us.last.y_offset == 20 && us.last.offset == 40u + 20u * 3200u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50c, 2, 800) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 4);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50e, 2, 900) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 4);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 5 && us.last.valid == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x506, 2, 16) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x502, 2, 800) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x504, 2, 600) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50c, 2, 800) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x510, 2, 10) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x512, 2, 20) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 6 && us.last.valid == 1 && us.last.bpp == 16 && us.last.bytepp == 2);
    HS_PCI_TEST_CHECK(us.last.stride == 1600 && us.last.size == 1600ull * 600ull);
    HS_PCI_TEST_CHECK(us.last.offset == 20u + 20u * 1600u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x604, 4, 0xbebebebeu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 7 && us.last.big_endian == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x604, 4, 0xbebebebeu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.calls == 7);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x506, 2, 24) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.last.valid == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x506, 2, 32) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x502, 2, 32) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.last.valid == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x502, 2, 1600) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x504, 2, 1200) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x508, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(us.last.valid == 0);

    const uint8_t *vram = NULL;
    size_t vram_size = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_bochs_display_vram_get(&g_disp, &vram, &vram_size) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(vram == g_vram && vram_size == sizeof(g_vram));
    hs_common_pci_bochs_display_deinit(&g_disp);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
