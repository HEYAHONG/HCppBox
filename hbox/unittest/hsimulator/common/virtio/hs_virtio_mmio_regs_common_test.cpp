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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.config_size_max = 4;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 4) == HS_COMMON_VIRTIO_MAGIC_VALUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x004, 4) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x008, 4) == HS_COMMON_VIRTIO_DEVICE_ID_NET);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x00c, 4) == HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x002, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x018, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 1, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    for(uint32_t sel = 0; sel < 5; sel++)
    {
        hs_common_virtio_mmio_bus_write(m, 0x014, 4, sel);
        uint32_t expected = sel < HS_COMMON_VIRTIO_FEATURE_WORDS ?
                hs_common_virtio_device_host_features_get(&dev.base)->word[sel] : 0;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x010, 4) == expected);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x014, 4) == 0);
    }
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 7);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x024, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x020, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0x10000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x030, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 8);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x038, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0fc, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x000, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x004, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 4) == HS_COMMON_VIRTIO_MAGIC_VALUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x004, 4) == 2);
    hs_common_virtio_device_lock(&dev.base);
    hs_common_virtio_device_interrupt_raise_locked(&dev.base, 0x1);
    hs_common_virtio_device_interrupt_raise_locked(&dev.base, 0x2);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 3);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 2);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 0xffffff00u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 2);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0fc, 4) == 1);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
