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
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 1, 0x4100, 8, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 1, 1);
    hs_virtio_test_split_avail(&fx.mem, 2);
    hs_common_virtio_queue_cursor_t cur;
    hs_common_virtio_chain_t c0, c1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cur.initialized == 1 && cur.seq_base == 0 && cur.split_next_idx == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &c0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(c0.id == 0 && c0.seq == 0 && c0.ndescs == 1);
    HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 0 && q->inuse == 0 && q->seq_next == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &c1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(c1.id == 1 && c1.seq == 1);
    HS_VIRTIO_TEST_CHECK(cur.peeked == 2 && cur.inuse_add == 2 && cur.split_next_idx == 2);
    hs_common_virtio_chain_t c2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &c2) == HS_COMMON_VIRTIO_ERR_EMPTY);
    HS_VIRTIO_TEST_CHECK(q->flags.broken == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_commit_locked(q, &cur) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cur.initialized == 0);
    HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 2 && q->inuse == 2 && q->seq_next == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3024) == 2);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx2, false, 4));
    q = fx2.q;
    q->inuse = 3;
    hs_virtio_test_split_desc(&fx2.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_ring(&fx2.mem, 0, 0);
    hs_virtio_test_split_ring(&fx2.mem, 1, 0);
    hs_virtio_test_split_avail(&fx2.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &c0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->inuse == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &c1) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
