#include "hs_virtio_test_common.h"

static uint32_t g_cfg_size = 8;

static uint32_t test_dyn_size(void *usr, const hs_common_virtio_device_t *dev)
{
    (void)usr; (void)dev;
    return g_cfg_size;
}

static bool run(void)
{
    {
        hs_virtio_test_mem_t mem;
        hs_virtio_test_lock_t lock;
        hs_virtio_test_irq_t irq;
        hs_virtio_test_mem_init(&mem);
        hs_virtio_test_lock_init(&lock);
        hs_virtio_test_irq_init(&irq, &lock);
        hs_virtio_test_device_t dev;
        hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
        dev.ops.config_size_max = 8;
        dev.ops.config_size_get = test_dyn_size;
        for(uint32_t i = 0; i < 8; i++) dev.config_space[i] = (uint8_t)(0x10 + i);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &dev.mmio;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0x10);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x102, 2) == 0x1312);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x104, 4) == 0x17161514u);
        HS_VIRTIO_TEST_CHECK(dev.last_config_legacy_native == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x101, 2) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 8) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x108, 1) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x102, 2, 0xaabb);
        HS_VIRTIO_TEST_CHECK(dev.config_space[2] == 0xbb && dev.config_space[3] == 0xaa);
        hs_common_virtio_mmio_bus_write(m, 0x104, 4, 0x11223344u);
        HS_VIRTIO_TEST_CHECK(dev.config_space[4] == 0x44 && dev.config_space[7] == 0x11);
        hs_common_virtio_mmio_bus_write(m, 0x100, 1, 0x99);
        HS_VIRTIO_TEST_CHECK(dev.config_space[0] == 0x99);
        g_cfg_size = 4;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x104, 4) == 0);
        g_cfg_size = 8;
        dev.ops.config_read = NULL;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0);
        dev.ops.config_read = hs_virtio_test_dummy_config_read;
        dev.flags.fail_config_read = 1;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0);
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
        dev.ops.config_size_max = 8;
        for(uint32_t i = 0; i < 8; i++) dev.config_space[i] = (uint8_t)(0x20 + i);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &dev.mmio;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 2) == 0x2120);
        HS_VIRTIO_TEST_CHECK(dev.last_config_legacy_native == 1);
        hs_common_virtio_mmio_bus_write(m, 0x102, 2, 0xddcc);
        HS_VIRTIO_TEST_CHECK(dev.config_space[2] == 0xcc && dev.config_space[3] == 0xdd);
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
        dev.ops.config_size_max = 0;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(&dev.mmio, 0x100, 1) == 0);
        hs_common_virtio_mmio_bus_write(&dev.mmio, 0x100, 1, 1);
        hs_common_virtio_mmio_deinit(&dev.mmio);
        hs_common_virtio_device_deinit(&dev.base);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
