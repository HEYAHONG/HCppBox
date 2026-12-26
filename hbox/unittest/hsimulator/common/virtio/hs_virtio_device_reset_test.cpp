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
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_PACKED);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_RING_PACKED);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
    HS_VIRTIO_TEST_CHECK(q != NULL && q->flags.packed == 1);
    uint32_t gen_before = hs_common_virtio_device_config_generation_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 1 && dev.last_reset_legacy == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_guest_features_get(&dev.base)->word[0] == 0 &&
                         hs_common_virtio_device_guest_features_get(&dev.base)->word[1] == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_features_ok(&dev.base));
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->flags.packed == 0 && q->flags.resetting == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen_before + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 0);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
