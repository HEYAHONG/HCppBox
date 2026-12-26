#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_avail(&fx.mem, 1);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_common_virtio_chain_t c;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_completion_t comp;
    memset(&comp, 0, sizeof(comp));
    comp.id = c.id; comp.len = 1; comp.ndescs = 1; comp.seq = c.seq;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &comp, 1, true, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->flags.notify_pending == 1);
    hs_common_virtio_queue_disable_locked(q);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->flags.notify_pending == 0 &&
                         q->flags.notify_wrap_toggled == 0 && q->notify_old == 0 && q->notify_new == 0);
    uint32_t reads = fx.mem.read_calls;
    uint32_t writes = fx.mem.write_calls;
    uint32_t irq_calls = fx.irq.calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    HS_VIRTIO_TEST_CHECK(fx.mem.read_calls == reads && fx.mem.write_calls == writes);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == irq_calls);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 1 && q->flags.notify_pending == 0);
    reads = fx.mem.read_calls;
    writes = fx.mem.write_calls;
    irq_calls = fx.irq.calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    HS_VIRTIO_TEST_CHECK(fx.mem.read_calls == reads && fx.mem.write_calls == writes);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == irq_calls);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
