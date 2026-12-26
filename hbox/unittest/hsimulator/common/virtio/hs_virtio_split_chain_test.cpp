#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x5000, 4, HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 1, 0x5100, 8, 0, 0);
    hs_virtio_test_split_avail(&fx.mem, 1);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.ndescs == 2 && chain.seg_count == 2 && chain.has_write == 1);
    HS_VIRTIO_TEST_CHECK(chain.segs[0].write == 1 && chain.segs[1].write == 0);
    HS_VIRTIO_TEST_CHECK(chain.writable_len == 4 && chain.readable_len == 8);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 4; c.ndescs = chain.ndescs; c.seq = chain.seq;
    bool notified = false;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);

    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x5100, 0, HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 1, 0x5200, 4, 0, 0);
    hs_virtio_test_split_ring(&fx.mem, 1, 0);
    hs_virtio_test_split_avail(&fx.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.ndescs == 2 && chain.seg_count == 1 && chain.segs[0].len == 4);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx2, false, 4));
    hs_virtio_test_split_desc(&fx2.mem, 0x1000, 0, 0x5000, 4, HS_COMMON_VIRTIO_DESC_F_NEXT, 9);
    hs_virtio_test_split_avail(&fx2.mem, 1);
    hs_virtio_test_split_ring(&fx2.mem, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx2.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_virtio_test_fixture_finish(&fx2);

    hs_virtio_test_fixture_t fx3;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx3, false, 4));
    hs_virtio_test_split_desc(&fx3.mem, 0x1000, 0, 0x5000, 4, HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&fx3.mem, 0x1000, 1, 0x5100, 4, HS_COMMON_VIRTIO_DESC_F_NEXT, 0);
    hs_virtio_test_split_avail(&fx3.mem, 1);
    hs_virtio_test_split_ring(&fx3.mem, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx3.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx3.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx3);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
