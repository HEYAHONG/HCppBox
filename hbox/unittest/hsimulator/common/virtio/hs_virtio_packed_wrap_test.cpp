#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 3));
    hs_common_virtio_queue_t *q = fx.q;
    HS_VIRTIO_TEST_CHECK(q->size == 3);
    q->next_avail_off = 2;
    q->avail_wrap = 1;
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 2, 0x4200, 2, 2, HS_COMMON_VIRTIO_DESC_F_AVAIL | HS_COMMON_VIRTIO_DESC_F_NEXT);
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x4100, 3, 0xBEEF, HS_COMMON_VIRTIO_DESC_F_USED);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.id == 0xBEEF && chain.ndescs == 2 && chain.readable_len == 5 && chain.seg_count == 2);
    HS_VIRTIO_TEST_CHECK(q->next_avail_off == 1 && q->avail_wrap == 0 && q->inuse == 2);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 5; c.ndescs = chain.ndescs; c.seq = chain.seq;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->next_used_off == 2 && q->used_wrap == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x100e) == 0x8080);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 3));
    q = fx2.q;
    q->next_avail_off = 2;
    q->avail_wrap = 1;
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 2, 0x4200, 2, 7, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 0, 0x4100, 2, 8, HS_COMMON_VIRTIO_DESC_F_USED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.id == 7 && q->next_avail_off == 0 && q->avail_wrap == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.id == 8 && q->next_avail_off == 1 && q->avail_wrap == 0);
    q->next_used_off = 2;
    q->used_wrap = 1;
    hs_virtio_test_mem_store_u16(&fx2.mem, 0x2002, 1);
    memset(&c, 0, sizeof(c));
    c.id = 7; c.len = 2; c.ndescs = 1; c.seq = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->next_used_off == 0 && q->used_wrap == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx2.mem, 0x1000 + 2 * 16 + 14) == 0x8080);
    c.id = 8; c.len = 2; c.ndescs = 1; c.seq = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->next_used_off == 1 && q->used_wrap == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx2.mem, 0x1000 + 14) == 0);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
