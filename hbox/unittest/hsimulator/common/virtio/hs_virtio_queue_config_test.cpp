#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_is_ready_locked(q));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q, 8) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_desc_addr_locked(q, 0x2000) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(q->desc_addr == 0x1000 && q->size == 4);
    hs_common_virtio_queue_disable_locked(q);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_queue_is_ready_locked(q));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q, 0) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q, 5) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q, 3) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->flags.config_dirty == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q, 4) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_desc_low_locked(q, 0x1008) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_desc_high_locked(q, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->desc_addr == 0x1008);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_desc_addr_locked(q, 0x1000) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 1 && q->flags.config_dirty == 0);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx2, false, 4));
    hs_common_virtio_queue_disable_locked(fx2.q);
    /* 未 FEATURES_OK 的现代队列拒绝启用 */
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
        hs_common_virtio_queue_t *q2 = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q2, 4) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_desc_addr_locked(q2, 0x1000) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_driver_addr_locked(q2, 0x2000) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_device_addr_locked(q2, 0x3000) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q2) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(q2->flags.ready == 0);
        hs_common_virtio_device_deinit(&dev.base);
    }
    hs_virtio_test_fixture_finish(&fx2);

    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx3;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx3, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 3));
    HS_VIRTIO_TEST_CHECK(fx3.q->size == 3 && fx3.q->flags.packed == 1 && fx3.q->flags.ready == 1);
    hs_virtio_test_fixture_finish(&fx3);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
