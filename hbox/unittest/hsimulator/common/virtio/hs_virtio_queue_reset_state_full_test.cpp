#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_avail(&fx.mem, 1);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    q->flags.config_dirty = 1;
    q->legacy_pfn = 5;
    q->legacy_align = 16;
    q->flags.broken = 1;
    hs_common_virtio_queue_reset_state_locked(q);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->flags.broken == 0 && q->flags.resetting == 0);
    HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 0 && q->used_idx == 0 && q->inuse == 0 && q->seq_next == 0 &&
                         q->next_avail_off == 0 && q->avail_wrap == 1 && q->next_used_off == 0 && q->used_wrap == 1);
    HS_VIRTIO_TEST_CHECK(q->size == 4 && q->desc_addr == 0x1000 && q->driver_addr == 0x2000 && q->device_addr == 0x3000);
    HS_VIRTIO_TEST_CHECK(q->flags.desc_set && q->flags.driver_set && q->flags.device_set && q->flags.config_dirty &&
                         q->size_max == 4 && q->role == 1 && q->flags.packed == 0);
    HS_VIRTIO_TEST_CHECK(q->legacy_pfn == 5 && q->legacy_align == 16);
    hs_common_virtio_queue_reset_full_locked(q);
    HS_VIRTIO_TEST_CHECK(q->size == 0 && q->desc_addr == 0 && q->driver_addr == 0 && q->device_addr == 0);
    HS_VIRTIO_TEST_CHECK(!q->flags.desc_set && !q->flags.driver_set && !q->flags.device_set &&
                         !q->flags.config_dirty && q->legacy_pfn == 0 && q->legacy_align == 0);
    HS_VIRTIO_TEST_CHECK(q->size_max == 4 && q->role == 1 && q->flags.packed == 0 && q->flags.ready == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_size_locked(q, 4) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_desc_addr_locked(q, 0x1000) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_driver_addr_locked(q, 0x2000) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_device_addr_locked(q, 0x3000) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 1);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
