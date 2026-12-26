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
    HS_VIRTIO_TEST_CHECK(dev.base.flags.initialized == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.ops_init_called == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.legacy == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.transport_bound == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.transport_bound == 1);
    uint8_t b = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, &b, 1, true) == HS_COMMON_VIRTIO_ERR_RANGE);
    hs_common_virtio_mmio_deinit(&dev.mmio);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.transport_bound == 0);
    hs_common_virtio_device_deinit(&dev.base);
    HS_VIRTIO_TEST_CHECK(dev.deinit_calls == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.initialized == 0);
    hs_common_virtio_device_deinit(&dev.base);
    HS_VIRTIO_TEST_CHECK(dev.deinit_calls == 1);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.init = NULL;
    dev.ops.deinit = hs_virtio_test_dummy_deinit;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.initialized == 1 && dev.base.flags.ops_init_called == 0);
    hs_common_virtio_device_deinit(&dev.base);
    HS_VIRTIO_TEST_CHECK(dev.deinit_calls == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
