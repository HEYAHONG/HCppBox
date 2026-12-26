#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3024) == 0);
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    for(uint32_t i = 0; i < 3; i++)
    {
        hs_virtio_test_split_ring(&fx.mem, i, 0);
    }
    hs_virtio_test_split_avail(&fx.mem, 3);
    hs_common_virtio_chain_t chain;
    for(uint16_t i = 1; i <= 3; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q->last_avail_idx == i);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3024) == i);
    }
    hs_virtio_test_mem_store_u16(&fx.mem, 0x3000, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(q, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_virtio_test_mem_load_u16(&fx.mem, 0x3000) & 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3024) == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(q, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3024) == 6);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx1;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx1, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, false, 1));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx1.mem, 0x300c) == 0);
    hs_virtio_test_split_desc(&fx1.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_ring(&fx1.mem, 0, 0);
    hs_virtio_test_split_avail(&fx1.mem, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx1.q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(fx1.q, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx1.mem, 0x300c) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(fx1.q, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx1.mem, 0x300c) == 1);
    hs_virtio_test_fixture_finish(&fx1);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
