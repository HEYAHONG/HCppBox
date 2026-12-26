#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, false, 4));
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 2, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 1, 0);
    hs_virtio_test_split_avail(&fx.mem, 2);
    hs_common_virtio_chain_t chains[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[0]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[1]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chains[0].seq == 0 && chains[1].seq == 1);
    hs_common_virtio_completion_t comps[2];
    memset(comps, 0, sizeof(comps));
    comps[0].id = 0; comps[0].len = 1; comps[0].ndescs = 1; comps[0].seq = 0;
    comps[1].id = 0; comps[1].len = 1; comps[1].ndescs = 1; comps[1].seq = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(fx.q, comps, 2, false, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.q->inuse == 0 && fx.q->seq_complete == 2 && fx.q->used_idx == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.q->seq_next == 0 && fx.q->seq_complete == 0 && fx.q->inuse == 0 &&
                         fx.q->last_avail_idx == 0 && fx.q->used_idx == 0 && fx.q->flags.broken == 0);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, false, 4));
    hs_virtio_test_split_desc(&fx2.mem, 0x1000, 0, 0x4000, 2, 0, 0);
    hs_virtio_test_split_ring(&fx2.mem, 0, 0);
    hs_virtio_test_split_ring(&fx2.mem, 1, 0);
    hs_virtio_test_split_avail(&fx2.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chains[0]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chains[1]) == HS_COMMON_VIRTIO_OK);
    comps[1].seq = 2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(fx2.q, comps, 2, false, NULL) == HS_COMMON_VIRTIO_ERR_ORDER);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1);
    HS_VIRTIO_TEST_CHECK(fx2.q->used_idx == 0);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
