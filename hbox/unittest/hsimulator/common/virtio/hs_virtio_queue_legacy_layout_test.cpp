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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 2, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    hs_common_virtio_queue_t *q0 = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
    hs_common_virtio_queue_t *q1 = hs_common_virtio_device_queue_get_locked(&dev.base, 1);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x040, 4) == 1);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 1 && q0->legacy_pfn == 1);
    HS_VIRTIO_TEST_CHECK(q0->desc_addr == 0x1000);
    HS_VIRTIO_TEST_CHECK(q0->driver_addr == 0x1040);
    HS_VIRTIO_TEST_CHECK(q0->device_addr == 0x1050);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 8);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 8);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 2);
    HS_VIRTIO_TEST_CHECK(q0->size == 4 && q0->legacy_align == 4 && q0->legacy_pfn == 1);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 2);
    HS_VIRTIO_TEST_CHECK(q1->flags.ready == 1 && q1->legacy_pfn == 2);
    HS_VIRTIO_TEST_CHECK(q1->desc_addr == 0x2000 && q1->driver_addr == 0x2040 && q1->device_addr == 0x3000);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 0);
    HS_VIRTIO_TEST_CHECK(q1->flags.ready == 0 && q1->legacy_pfn == 0 && q1->size == 0);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 1 && q0->legacy_pfn == 1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 0 && q0->legacy_pfn == 0);
    HS_VIRTIO_TEST_CHECK(m->guest_page_size == 0);

    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 8);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 0 && q0->legacy_pfn == 0);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 2);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 1 && q0->legacy_pfn == 2 && q0->desc_addr == 0x10);
    HS_VIRTIO_TEST_CHECK(q0->driver_addr == 0x50 && q0->device_addr == 0x60);

    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 2);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 1);
    HS_VIRTIO_TEST_CHECK(q0->legacy_align == 0);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 1 && q0->desc_addr == 0x1000 && q0->device_addr == 0x2000);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
