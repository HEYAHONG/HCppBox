#include "hs_virtio_test_common.h"

static bool activate(hs_virtio_test_device_t *dev, hs_common_virtio_mmio_t *m,
        uint32_t page, uint32_t qsel, uint32_t size, uint32_t align, uint32_t pfn)
{
    (void)dev;
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, qsel);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, page);
    if(size != 0) hs_common_virtio_mmio_bus_write(m, 0x038, 4, size);
    if(align != 0xffffffffu) hs_common_virtio_mmio_bus_write(m, 0x03c, 4, align);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, pfn);
    return hs_common_virtio_mmio_bus_read(m, 0x040, 4) == pfn;
}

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

    HS_VIRTIO_TEST_CHECK(activate(&dev, m, 4096, 0, 4, 4, 1));
    HS_VIRTIO_TEST_CHECK(q0->desc_addr == 0x1000 && q0->driver_addr == 0x1040 && q0->device_addr == 0x1050);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(activate(&dev, m, 4096, 0, 8, 16, 1));
    HS_VIRTIO_TEST_CHECK(q0->driver_addr == 0x1080 && q0->device_addr == 0x10a0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(activate(&dev, m, 4096, 0, 4, 4096, 1));
    HS_VIRTIO_TEST_CHECK(q0->device_addr == 0x2000);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 3);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 6);
    HS_VIRTIO_TEST_CHECK(q0->legacy_align == 0);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    HS_VIRTIO_TEST_CHECK(q0->device_addr == 0x2000);

    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(activate(&dev, m, 8, 0, 4, 0, 1) == false);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 0 && q0->legacy_pfn == 0);
    HS_VIRTIO_TEST_CHECK(activate(&dev, m, 8, 0, 0, 0, 2));
    HS_VIRTIO_TEST_CHECK(q0->desc_addr == 0x10 && q0->driver_addr == 0x50 && q0->device_addr == 0x60);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 0);

    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(activate(&dev, m, 4096, 0, 4, 4096, 1));
    HS_VIRTIO_TEST_CHECK(activate(&dev, m, 4096, 1, 4, 4096, 2));
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 1 && q1->flags.ready == 1);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 0);
    HS_VIRTIO_TEST_CHECK(q1->flags.ready == 0 && q1->legacy_pfn == 0);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 1 && q0->legacy_pfn == 1);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
