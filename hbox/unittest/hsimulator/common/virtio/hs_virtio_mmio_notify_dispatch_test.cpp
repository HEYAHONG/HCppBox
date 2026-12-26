#include "hs_virtio_test_common.h"

static bool run(void)
{
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &fx.dev.mmio;
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 1);
        HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 0);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 1 && fx.dev.last_notify_index == 0);
        fx.dev.notify_result = HS_COMMON_VIRTIO_ERR_IO;
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 2);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 2);
        hs_common_virtio_mmio_deinit(m);
        hs_virtio_test_fixture_finish(&fx);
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
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER);
        hs_common_virtio_mmio_bus_write(m, 0x024, 4, 1);
        hs_common_virtio_mmio_bus_write(m, 0x020, 4, 1);
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_FEATURES_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_features_ok(&dev.base));
        hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
        HS_VIRTIO_TEST_CHECK(q != NULL);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 0);
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 1);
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
        hs_common_virtio_mmio_t *m = &dev.mmio;
        hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
        hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
        hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 1);
        hs_common_virtio_mmio_deinit(m);
        hs_common_virtio_device_deinit(&dev.base);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
