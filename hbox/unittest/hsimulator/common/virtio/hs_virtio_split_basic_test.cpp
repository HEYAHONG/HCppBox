#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 8, 0, 0);
    hs_virtio_test_split_avail(&fx.mem, 1);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.id == 0 && chain.ndescs == 1 && chain.seg_count == 1);
    HS_VIRTIO_TEST_CHECK(chain.segs[0].addr == 0x4000 && chain.segs[0].len == 8 && chain.segs[0].write == 0);
    HS_VIRTIO_TEST_CHECK(chain.readable_len == 8 && chain.writable_len == 0 && chain.seq == 0);
    HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 1 && q->inuse == 1 && q->seq_next == 1);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 5; c.ndescs = chain.ndescs; c.seq = chain.seq;
    bool notified = false;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    HS_VIRTIO_TEST_CHECK(q->inuse == 0 && q->used_idx == 1 && q->flags.notify_pending == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3004) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3008) == 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 1);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 1 && fx.irq.rises == 1);
    hs_common_virtio_device_interrupt_ack(&fx.dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(fx.irq.falls == 1);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
