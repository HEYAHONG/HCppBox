#include "hs_virtio_test_common.h"

static uint32_t g_commit_calls;

static void count_commit(void *usr, hs_common_virtio_device_t *dev, bool legacy)
{
    (void)usr; (void)dev; (void)legacy;
    g_commit_calls++;
}

static bool run(void)
{
    g_commit_calls = 0;
    {
        hs_virtio_test_mem_t mem;
        hs_virtio_test_lock_t lock;
        hs_virtio_test_irq_t irq;
        hs_virtio_test_mem_init(&mem);
        hs_virtio_test_lock_init(&lock);
        hs_virtio_test_irq_init(&irq, &lock);
        hs_virtio_test_device_t dev;
        hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
        dev.ops.features_commit = count_commit;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &dev.mmio;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x080, 4, 0x1234);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x080, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0ac, 4) == 0);
        HS_VIRTIO_TEST_CHECK(m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0fc, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x028, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
        HS_VIRTIO_TEST_CHECK(m->guest_page_size == 4096);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x03c, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x040, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x014, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x010, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x024, 4, 1);
        hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0xffffffffu);
        HS_VIRTIO_TEST_CHECK(g_commit_calls == 0 && dev.base.guest_features.word[0] == 0);
        uint32_t page = m->guest_page_size;
        hs_common_virtio_mmio_bus_write(m, 0x028, 2, 8192);
        hs_common_virtio_mmio_bus_write(m, 0x070, 2, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
        HS_VIRTIO_TEST_CHECK(m->guest_page_size == page);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 1) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 2) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 4) == HS_COMMON_VIRTIO_MAGIC_VALUE);
        hs_common_virtio_mmio_deinit(m);
        hs_common_virtio_device_deinit(&dev.base);
    }
    {
        hs_virtio_test_mem_t mem;
        hs_virtio_test_lock_t lock;
        hs_virtio_test_irq_t irq;
        hs_virtio_test_mem_init(&mem);
        hs_virtio_test_lock_init(&lock);
        hs_virtio_test_irq_init(&irq, &lock);
        hs_virtio_test_device_t dev;
        hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &dev.mmio;
        hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x028, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x03c, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x040, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
        hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4096);
        hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
        HS_VIRTIO_TEST_CHECK(m->guest_page_size == 0 && q->flags.ready == 0 && q->legacy_pfn == 0);
        hs_common_virtio_mmio_deinit(m);
        hs_common_virtio_device_deinit(&dev.base);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
