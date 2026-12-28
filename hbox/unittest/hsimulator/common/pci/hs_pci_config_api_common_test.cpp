#include "hs_pci_test_common.h"

static hs_pci_test_mem_t g_mem;
static hs_pci_test_lock_t g_lock;
static uint8_t g_usr;

static void g_deinit_cb(hs_common_pci_device_t *dev)
{
    (void)dev;
}

static void g_flush_cb(hs_common_pci_device_t *dev)
{
    (void)dev;
}

static bool g_bar_access_valid_cb(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    (void)dev;
    (void)bar;
    (void)offset;
    (void)width;
    return true;
}

static bool g_ac97_pcm_out_cb(void *usr, hs_common_pci_ac97_t *dev,
        uint8_t channel, const uint8_t *buf, size_t len, uint32_t rate)
{
    (void)usr;
    (void)dev;
    (void)channel;
    (void)buf;
    (void)len;
    (void)rate;
    return true;
}

static bool g_ac97_pcm_in_cb(void *usr, hs_common_pci_ac97_t *dev,
        uint8_t channel, uint8_t *buf, size_t len, uint32_t rate)
{
    (void)usr;
    (void)dev;
    (void)channel;
    (void)buf;
    (void)len;
    (void)rate;
    return true;
}

static bool g_nvme_read_cb(void *usr, hs_common_pci_nvme_t *dev,
        uint64_t lba, uint8_t *buf, uint32_t lba_count)
{
    (void)usr;
    (void)dev;
    (void)lba;
    (void)buf;
    (void)lba_count;
    return true;
}

static bool g_nvme_write_cb(void *usr, hs_common_pci_nvme_t *dev,
        uint64_t lba, const uint8_t *buf, uint32_t lba_count)
{
    (void)usr;
    (void)dev;
    (void)lba;
    (void)buf;
    (void)lba_count;
    return true;
}

static bool g_nvme_flush_cb(void *usr, hs_common_pci_nvme_t *dev)
{
    (void)usr;
    (void)dev;
    return true;
}

static bool test_guest_mem_and_lock(void)
{
    static hs_common_pci_guest_mem_t mem;
    memset(&mem, 0x5a, sizeof(mem));
    hs_common_pci_guest_mem_init(&mem);
    hs_common_pci_guest_mem_read_callback_t read = hs_pci_test_mem_read_cb;
    hs_common_pci_guest_mem_write_callback_t write = hs_pci_test_mem_write_cb;
    void *usr = &g_usr;
    hs_common_pci_guest_mem_callbacks_get(&mem, &read, &write, &usr);
    HS_PCI_TEST_CHECK(read == NULL && write == NULL && usr == NULL);
    hs_pci_test_mem_init(&g_mem);
    hs_common_pci_guest_mem_callbacks_set(&mem, hs_pci_test_mem_read_cb,
            hs_pci_test_mem_write_cb, &g_mem);
    hs_common_pci_guest_mem_callbacks_get(&mem, &read, &write, &usr);
    HS_PCI_TEST_CHECK(read == hs_pci_test_mem_read_cb &&
            write == hs_pci_test_mem_write_cb && usr == &g_mem);

    static hs_common_pci_lock_t lock;
    memset(&lock, 0x5a, sizeof(lock));
    hs_common_pci_lock_init(&lock);
    void (*lock_cb)(hs_common_pci_lock_t *) = hs_pci_test_lock_cb;
    void (*unlock_cb)(hs_common_pci_lock_t *) = hs_pci_test_unlock_cb;
    usr = &g_usr;
    hs_common_pci_lock_callbacks_get(&lock, &lock_cb, &unlock_cb, &usr);
    HS_PCI_TEST_CHECK(lock_cb == NULL && unlock_cb == NULL && usr == NULL);
    hs_pci_test_lock_init(&g_lock);
    hs_common_pci_lock_callbacks_set(&lock, hs_pci_test_lock_cb,
            hs_pci_test_unlock_cb, &g_lock);
    hs_common_pci_lock_callbacks_get(&lock, &lock_cb, &unlock_cb, &usr);
    HS_PCI_TEST_CHECK(lock_cb == hs_pci_test_lock_cb &&
            unlock_cb == hs_pci_test_unlock_cb && usr == &g_lock);
    return true;
}

static bool test_device_ops(void)
{
    static hs_common_pci_device_ops_t ops;
    memset(&ops, 0x5a, sizeof(ops));
    hs_common_pci_device_ops_init(&ops);
    bool (*config_read_cb)(hs_common_pci_device_t *, uint32_t, uint8_t, uint32_t *) = NULL;
    void (*config_write_cb)(hs_common_pci_device_t *, uint32_t, uint8_t, uint32_t) = NULL;
    uint64_t (*bar_read_cb)(hs_common_pci_device_t *, uint8_t, uint64_t, uint8_t) = NULL;
    void (*bar_write_cb)(hs_common_pci_device_t *, uint8_t, uint64_t, uint8_t, uint64_t) = NULL;
    bool (*bar_valid_cb)(hs_common_pci_device_t *, uint8_t, uint64_t, uint8_t) = NULL;
    hs_common_pci_error_t (*init_cb)(hs_common_pci_device_t *) = NULL;
    void (*deinit_cb)(hs_common_pci_device_t *) = NULL;
    hs_common_pci_error_t (*reset_cb)(hs_common_pci_device_t *, bool) = NULL;
    hs_common_pci_error_t (*loop_cb)(hs_common_pci_device_t *) = NULL;
    void (*flush_cb)(hs_common_pci_device_t *) = NULL;
    hs_common_pci_device_ops_config_get(&ops, &config_read_cb, &config_write_cb);
    hs_common_pci_device_ops_bar_get(&ops, &bar_read_cb, &bar_write_cb, &bar_valid_cb);
    hs_common_pci_device_ops_lifecycle_get(&ops, &init_cb, &deinit_cb, &reset_cb,
            &loop_cb, &flush_cb);
    HS_PCI_TEST_CHECK(config_read_cb == NULL && config_write_cb == NULL);
    HS_PCI_TEST_CHECK(bar_read_cb == NULL && bar_write_cb == NULL && bar_valid_cb == NULL);
    HS_PCI_TEST_CHECK(init_cb == NULL && deinit_cb == NULL && reset_cb == NULL &&
            loop_cb == NULL && flush_cb == NULL);

    hs_common_pci_device_ops_config_set(&ops, hs_pci_test_ops_config_read,
            hs_pci_test_ops_config_write);
    hs_common_pci_device_ops_config_get(&ops, &config_read_cb, &config_write_cb);
    HS_PCI_TEST_CHECK(config_read_cb == hs_pci_test_ops_config_read &&
            config_write_cb == hs_pci_test_ops_config_write);
    hs_common_pci_device_ops_bar_set(&ops, hs_pci_test_ops_bar_read,
            hs_pci_test_ops_bar_write, g_bar_access_valid_cb);
    hs_common_pci_device_ops_bar_get(&ops, &bar_read_cb, &bar_write_cb, &bar_valid_cb);
    HS_PCI_TEST_CHECK(bar_read_cb == hs_pci_test_ops_bar_read &&
            bar_write_cb == hs_pci_test_ops_bar_write &&
            bar_valid_cb == g_bar_access_valid_cb);
    hs_common_pci_device_ops_lifecycle_set(&ops, hs_pci_test_ops_init, g_deinit_cb,
            hs_pci_test_ops_reset, hs_pci_test_ops_loop, g_flush_cb);
    hs_common_pci_device_ops_lifecycle_get(&ops, &init_cb, &deinit_cb, &reset_cb,
            &loop_cb, &flush_cb);
    HS_PCI_TEST_CHECK(init_cb == hs_pci_test_ops_init && deinit_cb == g_deinit_cb &&
            reset_cb == hs_pci_test_ops_reset && loop_cb == hs_pci_test_ops_loop &&
            flush_cb == g_flush_cb);
    return true;
}

static bool test_host_window_and_mode(void)
{
    static hs_common_pci_host_mmio_window_t window;
    memset(&window, 0x5a, sizeof(window));
    hs_common_pci_host_mmio_window_init(&window);
    uint64_t base = 1, size = 1;
    hs_common_pci_host_mmio_window_get(&window, &base, &size);
    HS_PCI_TEST_CHECK(base == 0 && size == 0);
    hs_common_pci_host_mmio_window_set(&window, 0x20000000ull, 0x20000ull);
    hs_common_pci_host_mmio_window_get(&window, &base, &size);
    HS_PCI_TEST_CHECK(base == 0x20000000ull && size == 0x20000ull);

    static hs_common_pci_bochs_display_mode_t mode;
    memset(&mode, 0x5a, sizeof(mode));
    hs_common_pci_bochs_display_mode_init(&mode);
    uint32_t width = 1, height = 1, bpp = 1, bytepp = 1, stride = 1;
    uint32_t virt_width = 1, x_offset = 1, y_offset = 1;
    uint64_t offset = 1, mem_size = 1;
    bool valid = true, big_endian = true;
    hs_common_pci_bochs_display_mode_geometry_get(&mode, &width, &height,
            &bpp, &bytepp, &stride);
    hs_common_pci_bochs_display_mode_virtual_get(&mode, &virt_width,
            &x_offset, &y_offset);
    hs_common_pci_bochs_display_mode_memory_get(&mode, &offset, &mem_size);
    hs_common_pci_bochs_display_mode_flags_get(&mode, &valid, &big_endian);
    HS_PCI_TEST_CHECK(width == 0 && height == 0 && bpp == 0 && bytepp == 0 &&
            stride == 0);
    HS_PCI_TEST_CHECK(virt_width == 0 && x_offset == 0 && y_offset == 0);
    HS_PCI_TEST_CHECK(offset == 0 && mem_size == 0);
    HS_PCI_TEST_CHECK(!valid && !big_endian);
    hs_common_pci_bochs_display_mode_geometry_set(&mode, 800, 600, 32, 4, 3200);
    hs_common_pci_bochs_display_mode_virtual_set(&mode, 1024, 10, 20);
    hs_common_pci_bochs_display_mode_memory_set(&mode, 0x1000, 0x200000);
    hs_common_pci_bochs_display_mode_flags_set(&mode, true, true);
    hs_common_pci_bochs_display_mode_geometry_get(&mode, &width, &height,
            &bpp, &bytepp, &stride);
    hs_common_pci_bochs_display_mode_virtual_get(&mode, &virt_width,
            &x_offset, &y_offset);
    hs_common_pci_bochs_display_mode_memory_get(&mode, &offset, &mem_size);
    hs_common_pci_bochs_display_mode_flags_get(&mode, &valid, &big_endian);
    HS_PCI_TEST_CHECK(width == 800 && height == 600 && bpp == 32 &&
            bytepp == 4 && stride == 3200);
    HS_PCI_TEST_CHECK(virt_width == 1024 && x_offset == 10 && y_offset == 20);
    HS_PCI_TEST_CHECK(offset == 0x1000 && mem_size == 0x200000);
    HS_PCI_TEST_CHECK(valid && big_endian);
    return true;
}

static bool test_backends(void)
{
    static hs_common_pci_ac97_backend_t ac97;
    memset(&ac97, 0x5a, sizeof(ac97));
    hs_common_pci_ac97_backend_init(&ac97);
    bool (*pcm_out)(void *, hs_common_pci_ac97_t *, uint8_t, const uint8_t *,
            size_t, uint32_t) = g_ac97_pcm_out_cb;
    bool (*pcm_in)(void *, hs_common_pci_ac97_t *, uint8_t, uint8_t *,
            size_t, uint32_t) = g_ac97_pcm_in_cb;
    void *usr = &g_usr;
    hs_common_pci_ac97_backend_callbacks_get(&ac97, &pcm_out, &pcm_in, &usr);
    HS_PCI_TEST_CHECK(pcm_out == NULL && pcm_in == NULL && usr == NULL);
    hs_common_pci_ac97_backend_callbacks_set(&ac97, g_ac97_pcm_out_cb,
            g_ac97_pcm_in_cb, &g_usr);
    hs_common_pci_ac97_backend_callbacks_get(&ac97, &pcm_out, &pcm_in, &usr);
    HS_PCI_TEST_CHECK(pcm_out == g_ac97_pcm_out_cb && pcm_in == g_ac97_pcm_in_cb &&
            usr == &g_usr);

    static hs_common_pci_nvme_backend_t nvme;
    memset(&nvme, 0x5a, sizeof(nvme));
    hs_common_pci_nvme_backend_init(&nvme);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_backend_block_count_get(&nvme) == 0);
    bool (*read_cb)(void *, hs_common_pci_nvme_t *, uint64_t, uint8_t *,
            uint32_t) = g_nvme_read_cb;
    bool (*write_cb)(void *, hs_common_pci_nvme_t *, uint64_t, const uint8_t *,
            uint32_t) = g_nvme_write_cb;
    bool (*flush_cb)(void *, hs_common_pci_nvme_t *) = g_nvme_flush_cb;
    usr = &g_usr;
    hs_common_pci_nvme_backend_callbacks_get(&nvme, &read_cb, &write_cb,
            &flush_cb, &usr);
    HS_PCI_TEST_CHECK(read_cb == NULL && write_cb == NULL && flush_cb == NULL &&
            usr == NULL);
    hs_common_pci_nvme_backend_block_count_set(&nvme, 4096);
    hs_common_pci_nvme_backend_callbacks_set(&nvme, g_nvme_read_cb,
            g_nvme_write_cb, g_nvme_flush_cb, &g_usr);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_backend_block_count_get(&nvme) == 4096);
    hs_common_pci_nvme_backend_callbacks_get(&nvme, &read_cb, &write_cb,
            &flush_cb, &usr);
    HS_PCI_TEST_CHECK(read_cb == g_nvme_read_cb && write_cb == g_nvme_write_cb &&
            flush_cb == g_nvme_flush_cb && usr == &g_usr);
    return true;
}

static bool run(void)
{
    return test_guest_mem_and_lock() && test_device_ops() &&
           test_host_window_and_mode() && test_backends();
}

int main(void)
{
    return run() ? 0 : 1;
}
