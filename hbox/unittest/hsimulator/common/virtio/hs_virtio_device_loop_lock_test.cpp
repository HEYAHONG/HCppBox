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
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    uint32_t locks_before = lock.lock_calls;
    uint32_t unlocks_before = lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == locks_before + 1);
    HS_VIRTIO_TEST_CHECK(lock.unlock_calls == unlocks_before + 1);
    HS_VIRTIO_TEST_CHECK(lock.depth == 0 && lock.max_depth == 1 && lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(dev.loop_calls == 0);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.loop_calls == 1);
    HS_VIRTIO_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0);
    dev.loop_result = HS_COMMON_VIRTIO_ERR_IO;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_ERR_IO);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
