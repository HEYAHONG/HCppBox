#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 1, 0);
    hs_virtio_test_split_avail(&fx.mem, 2);
    hs_common_virtio_queue_cursor_t cur;
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cur.peeked == 2 && cur.inuse_add == 2);
    hs_common_virtio_queue_peek_rollback_locked(q, &cur);
    HS_VIRTIO_TEST_CHECK(cur.initialized == 0 && cur.peeked == 0 && cur.inuse_add == 0);
    HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 0 && q->inuse == 0 && q->seq_next == 0);
    uint32_t count = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 10, &count) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(count == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.seq == 0 && chain.id == 0);
    hs_common_virtio_queue_peek_rollback_locked(q, &cur);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx2, false, 4));
    q = fx2.q;
    q->inuse = 4;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(q, &cur, &chain) == HS_COMMON_VIRTIO_ERR_EMPTY);
    HS_VIRTIO_TEST_CHECK(q->flags.broken == 0);
    hs_virtio_test_fixture_finish(&fx2);

    hs_virtio_test_fixture_t fx3;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx3, false, 4));
    hs_virtio_test_split_ring(&fx3.mem, 0, 9);
    hs_virtio_test_split_avail(&fx3.mem, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(fx3.q, &cur) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(fx3.q, &cur, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx3.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx3);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
