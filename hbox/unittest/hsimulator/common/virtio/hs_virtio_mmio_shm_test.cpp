#include "hs_virtio_test_common.h"

static bool test_dynamic_shm(void *usr, const hs_common_virtio_device_t *dev,
        uint32_t shmid, uint64_t *base, uint64_t *length)
{
    (void)usr; (void)dev;
    if(shmid == 5)
    {
        *base = 0x8000000001100000ULL;
        *length = 0x200000003ULL;
        return true;
    }
    if(shmid == 6)
    {
        *base = 0x1000;
        *length = 0;
        return true;
    }
    if(shmid == 7)
    {
        *base = UINT64_MAX;
        *length = 2;
        return true;
    }
    return false;
}

static bool run(void)
{
    {
        static const hs_common_virtio_shm_region_t regions[] = {
            { 1, 0x123456789abcdef0ULL, 0x100000002ULL },
            { 2, 0x2000ULL, 0x3000ULL },
        };
        hs_virtio_test_mem_t mem;
        hs_virtio_test_lock_t lock;
        hs_virtio_test_irq_t irq;
        hs_virtio_test_mem_init(&mem);
        hs_virtio_test_lock_init(&lock);
        hs_virtio_test_irq_init(&irq, &lock);
        hs_virtio_test_device_t dev;
        hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
        dev.ops.shm_regions = regions;
        dev.ops.shm_count = 2;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &dev.mmio;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0xffffffffu);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b4, 4) == 0xffffffffu);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b8, 4) == 0xffffffffu);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0bc, 4) == 0xffffffffu);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0x00000002u);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b4, 4) == 0x00000001u);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b8, 4) == 0x9abcdef0u);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0bc, 4) == 0x12345678u);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 2);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0x3000);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b8, 4) == 0x2000);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 999);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0xffffffffu);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0bc, 4) == 0xffffffffu);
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
        dev.ops.get_shm_region = test_dynamic_shm;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &dev.mmio;
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 5);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0x00000003u);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b4, 4) == 0x00000002u);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b8, 4) == 0x01100000u);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0bc, 4) == 0x80000000u);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 6);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0xffffffffu);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b8, 4) == 0xffffffffu);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 7);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0xffffffffu);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0bc, 4) == 0xffffffffu);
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
        hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_bus_write(&dev.mmio, 0x0ac, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(&dev.mmio, 0x0b0, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(&dev.mmio, 0x0b8, 4) == 0);
        hs_common_virtio_mmio_deinit(&dev.mmio);
        hs_common_virtio_device_deinit(&dev.base);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
