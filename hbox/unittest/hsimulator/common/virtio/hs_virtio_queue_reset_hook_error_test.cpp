#include "hs_virtio_test_common.h"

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
        hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 2, 4);
        hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_RESET);
        dev.queue_reset_result = HS_COMMON_VIRTIO_ERR_IO;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_features_t guest;
        hs_common_virtio_features_zero(&guest);
        hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
        hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_RING_RESET);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_queue_t *q0 = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
        hs_common_virtio_queue_t *q1 = hs_virtio_test_queue_split(&dev, 1, 4, 0x1100, 0x2200, 0x3300);
        HS_VIRTIO_TEST_CHECK(q0 != NULL && q1 != NULL);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_reset_with_hook_locked(&dev.base, q0) == HS_COMMON_VIRTIO_ERR_IO);
        HS_VIRTIO_TEST_CHECK(dev.queue_reset_calls == 1 && dev.last_queue_reset_index == 0);
        HS_VIRTIO_TEST_CHECK(q0->flags.ready == 0 && q0->flags.resetting == 0 && q0->flags.broken == 0);
        HS_VIRTIO_TEST_CHECK(q0->size == 0 && q0->desc_addr == 0 && q0->size_max == 4 && q0->role == 1);
        HS_VIRTIO_TEST_CHECK(q1->flags.ready == 1 && q1->size == 4 && q1->desc_addr == 0x1100 && q1->flags.broken == 0);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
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
        dev.ops.queue_reset = NULL;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_features_t guest;
        hs_common_virtio_features_zero(&guest);
        hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_queue_t *q0 = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
        HS_VIRTIO_TEST_CHECK(q0 != NULL);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_reset_with_hook_locked(&dev.base, q0) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q0->flags.ready == 0 && q0->flags.resetting == 0 && q0->flags.broken == 0 && q0->size == 0);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
        hs_common_virtio_device_deinit(&dev.base);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
