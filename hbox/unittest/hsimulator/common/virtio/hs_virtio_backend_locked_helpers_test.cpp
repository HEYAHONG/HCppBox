#include "hs_virtio_test_common.h"

static hs_common_virtio_backend_slot_t g_slots[2];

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
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    hs_virtio_test_split_desc(&mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_mem_store_u16(&mem, 0x2002, 1);
    hs_virtio_test_mem_store_u16(&mem, 0x2004, 0);
    hs_common_virtio_chain_t c;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_backend_t b;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_init(&b, &dev.base, g_slots, 2) == HS_COMMON_VIRTIO_OK);

    hs_common_virtio_device_lock(&dev.base);
    uint32_t lc = lock.lock_calls;
    uint32_t uc = lock.unlock_calls;
    uint32_t s = 0;
    uint64_t t = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_enqueue_locked(&b, q, &c, &dev, &s, &t) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s, t, 4, false, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_loop_locked(&b) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == lc && lock.unlock_calls == uc);
    HS_VIRTIO_TEST_CHECK(lock.depth == 1);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&mem, 0x3002) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    lc = lock.lock_calls;
    uc = lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == lc + 1 && lock.unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(lock.nested_lock_errors == 0 && lock.max_depth == 1);
    HS_VIRTIO_TEST_CHECK(irq.irq_in_lock == 0 && irq.calls >= 1);
    hs_common_virtio_backend_deinit(&b);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
