#include "hs_virtio_test_common.h"

static bool run(void)
{
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 2));
        hs_common_virtio_queue_t *q = fx.q;
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        hs_common_virtio_chain_t chain;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 1 && q->inuse == 1);
        hs_common_virtio_queue_disable_locked(q);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q, 4) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_desc_addr_locked(q, 0x1100) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_driver_addr_locked(q, 0x2200) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_device_addr_locked(q, 0x3300) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q->flags.config_dirty == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q->size == 4 && q->desc_addr == 0x1100 && q->driver_addr == 0x2200 && q->device_addr == 0x3300);
        HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 0 && q->used_idx == 0 && q->inuse == 0 && q->seq_next == 0);
        HS_VIRTIO_TEST_CHECK(q->flags.config_dirty == 0 && q->flags.ready == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_common_virtio_queue_t *q = fx.q;
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        hs_common_virtio_chain_t chain;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_queue_disable_locked(q);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 1 && q->inuse == 1 && q->seq_next == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_common_virtio_queue_disable_locked(fx.q);
        fx.q->flags.broken = 1;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(fx.q) == HS_COMMON_VIRTIO_ERR_QUEUE);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.ready == 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
