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
    hs_common_virtio_chain_t c1, c2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c2) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_completion_t comp;
    memset(&comp, 0, sizeof(comp));
    comp.id = c1.id; comp.len = 1; comp.ndescs = 1; comp.seq = c1.seq;
    bool notified = true;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &comp, 1, true, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!notified && q->flags.notify_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    HS_VIRTIO_TEST_CHECK(q->flags.notify_pending == 0);
    hs_common_virtio_device_interrupt_ack(&fx.dev.base, 1);
    comp.id = c2.id; comp.len = 2; comp.seq = c2.seq;
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2000, HS_COMMON_VIRTIO_AVAIL_F_NO_INTERRUPT);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &comp, 1, true, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!notified);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx2, false, 4));
    hs_virtio_test_split_desc(&fx2.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_avail(&fx2.mem, 1);
    hs_virtio_test_split_ring(&fx2.mem, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &c1) == HS_COMMON_VIRTIO_OK);
    memset(&comp, 0, sizeof(comp));
    comp.id = c1.id; comp.len = 1; comp.ndescs = 1; comp.seq = c1.seq;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(fx2.q, &comp, 1, true, &notified) == HS_COMMON_VIRTIO_OK);
    fx2.mem.fail_read_at_addr = 1;
    fx2.mem.fail_read_addr = 0x2000;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(fx2.q) == true);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.notify_pending == 0 && fx2.q->flags.broken == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx2.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&fx2.dev.base) & 1) != 0);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
