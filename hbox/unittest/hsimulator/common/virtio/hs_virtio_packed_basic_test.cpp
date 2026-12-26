#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    hs_common_virtio_queue_t *q = fx.q;
    HS_VIRTIO_TEST_CHECK(q->flags.packed == 1 && q->avail_wrap == 1 && q->used_wrap == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3000) == 0x8000);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == 0);
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x4000, 8, 0x1234, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2002, HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.id == 0x1234 && chain.ndescs == 1 && chain.seg_count == 1);
    HS_VIRTIO_TEST_CHECK(chain.readable_len == 8 && chain.writable_len == 0);
    HS_VIRTIO_TEST_CHECK(q->next_avail_off == 1 && q->inuse == 1 && q->avail_wrap == 1);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 5; c.ndescs = 1; c.seq = chain.seq; c.has_write = 1;
    bool notified = false;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    HS_VIRTIO_TEST_CHECK(q->inuse == 0 && q->next_used_off == 1 && q->used_wrap == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&fx.mem, 0x1000) == 0x4000);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x1008) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x100c) == 0x1234);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x100e) == 0x8082);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == 0);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
