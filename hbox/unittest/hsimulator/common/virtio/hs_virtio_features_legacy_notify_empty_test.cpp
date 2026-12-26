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
    hs_common_virtio_feature_set(&dev.ops.device_features, 24);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hs_common_virtio_device_host_features_get(&dev.base), 24));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_bus_write(&dev.mmio, 0x020, 4, (1u << 24));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_feature_negotiated(&dev.base, 24));
    hs_common_virtio_mmio_deinit(&dev.mmio);
    hs_common_virtio_device_deinit(&dev.base);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hs_common_virtio_device_host_features_get(&dev.base), 24));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_bus_write(&dev.mmio, 0x020, 4, (1u << 24));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated(&dev.base, 24));
    hs_common_virtio_mmio_deinit(&dev.mmio);
    hs_common_virtio_device_deinit(&dev.base);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    hs_common_virtio_feature_set(&dev.ops.device_features, 24);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hs_common_virtio_device_host_features_get(&dev.base), 24));
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
