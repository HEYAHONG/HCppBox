#include "hs_virtio_test_common.h"

static bool run(void)
{
    static const hs_common_virtio_shm_region_t regions[] = {
        { 0, 0x1000ULL, 0x100ULL },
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
    dev.ops.shm_count = 1;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    HS_VIRTIO_TEST_CHECK(m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0xffffffffu);
    hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0x100);
    hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0xffffffffu);
    hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0xffffffffu);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);

    static const hs_common_virtio_shm_region_t bad1[] = { { 0, 0x1000, 0x100 }, { 0, 0x2000, 0x100 } };
    static const hs_common_virtio_shm_region_t bad2[] = { { 0xffffffffu, 0x1000, 0x100 } };
    static const hs_common_virtio_shm_region_t bad3[] = { { 1, 0x1000, 0 } };
    static const hs_common_virtio_shm_region_t bad4[] = { { 1, UINT64_MAX, 2 } };
    const hs_common_virtio_shm_region_t *bads[] = { bad1, bad2, bad3, bad4 };
    const uint32_t counts[] = { 2, 1, 1, 1 };
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
        dev.ops.shm_regions = bads[i];
        dev.ops.shm_count = counts[i];
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
