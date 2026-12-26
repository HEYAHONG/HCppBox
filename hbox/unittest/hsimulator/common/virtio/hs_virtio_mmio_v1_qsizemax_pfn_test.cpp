#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_t dev;
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 8);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 3);
    HS_VIRTIO_TEST_CHECK(q->size == 0);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->legacy_pfn == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x040, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 1 && q->legacy_pfn == 1 && q->size == 4 && q->legacy_align == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 8);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 8);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 2);
    HS_VIRTIO_TEST_CHECK(q->size == 4 && q->legacy_align == 4 && q->legacy_pfn == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x040, 4) == 1);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 0);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->legacy_pfn == 0 && q->size == 0 && q->legacy_align == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 8);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 2);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->legacy_pfn == 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 1 && q->legacy_pfn == 1);
    HS_VIRTIO_TEST_CHECK(q->desc_addr == 0x1000 && q->driver_addr == 0x1040 && q->device_addr == 0x2000);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
