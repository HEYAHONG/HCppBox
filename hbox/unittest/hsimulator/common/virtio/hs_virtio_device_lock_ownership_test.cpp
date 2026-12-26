#include "hs_virtio_test_common.h"

static bool g_commit_saw_lock = false;

static void test_commit(void *usr, hs_common_virtio_device_t *dev, bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    if(m->lock != NULL && m->lock->depth == 1)
    {
        g_commit_saw_lock = true;
    }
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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.features_commit = test_commit;
    dev.ops.config_size_max = 4;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == 0 && lock.unlock_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == 1 && lock.unlock_calls == 1 && lock.max_depth == 1 && lock.nested_lock_errors == 0);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&dev.base, i, guest.word[i]) == HS_COMMON_VIRTIO_OK);
    }
    uint32_t lc = lock.lock_calls;
    uint32_t uc = lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_commit_saw_lock);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == lc + 1 && lock.unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    lc = lock.lock_calls;
    uc = lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == lc + 1 && lock.unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(irq.calls == 1 && irq.rises == 1 && irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(lock.depth == 0 && lock.unlock_errors == 0 && lock.nested_lock_errors == 0);
    uint8_t b[4] = { 0 };
    lc = lock.lock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == lc + 1 && lock.unlock_calls == lc + 1);
    lc = lock.lock_calls;
    hs_common_virtio_device_queues_refresh(&dev.base);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == lc + 1 && lock.unlock_calls == lc + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get_locked(&dev.base) != 0);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
