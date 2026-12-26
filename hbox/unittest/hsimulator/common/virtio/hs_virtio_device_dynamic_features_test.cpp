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
    dev.ops.get_features = hs_virtio_test_dummy_get_features;
    dev.flags.use_dynamic_features = 1;
    hs_common_virtio_features_zero(&dev.dynamic_features);
    hs_common_virtio_feature_set(&dev.dynamic_features, 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hs_common_virtio_device_host_features_get(&dev.base), 1));
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    hs_common_virtio_feature_set(&dev.dynamic_features, 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_refresh(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hs_common_virtio_device_host_features_get(&dev.base), 5));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 0);
    hs_common_virtio_feature_clear(&dev.dynamic_features, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_refresh(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hs_common_virtio_device_host_features_get(&dev.base), 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 2);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_refresh(&dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
