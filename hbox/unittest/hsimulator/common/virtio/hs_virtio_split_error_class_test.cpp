#include "hs_virtio_test_common.h"

static hs_common_virtio_backend_slot_t g_slots[1];

static bool run(void)
{
    hs_common_virtio_chain_t chain;
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_EMPTY);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
        hs_common_virtio_queue_disable_locked(fx.q);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_backend_t b;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_init(&b, &fx.dev.base, g_slots, 1) == HS_COMMON_VIRTIO_OK);
        uint32_t s = 0; uint64_t t = 0;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_enqueue_locked(&b, fx.q, &chain, NULL, &s, &t) == HS_COMMON_VIRTIO_OK);
        hs_virtio_test_split_ring(&fx.mem, 1, 0);
        hs_virtio_test_split_avail(&fx.mem, 2);
        hs_common_virtio_chain_t chain2;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain2) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_enqueue_locked(&b, fx.q, &chain2, NULL, &s, &t) == HS_COMMON_VIRTIO_ERR_FULL);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
        hs_common_virtio_backend_deinit(&b);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 7);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 2);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, UINT64_MAX, 2, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_RANGE);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        fx.mem.fail_read_at_addr = 1;
        fx.mem.fail_read_addr = 0x2002;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_IO);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_common_virtio_features_t offer;
        hs_common_virtio_features_zero(&offer);
        hs_common_virtio_feature_set(&offer, HS_COMMON_VIRTIO_F_IN_ORDER);
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &offer, false, 4));
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id; c.len = 1; c.ndescs = chain.ndescs; c.seq = chain.seq + 1;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_ERR_ORDER);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
