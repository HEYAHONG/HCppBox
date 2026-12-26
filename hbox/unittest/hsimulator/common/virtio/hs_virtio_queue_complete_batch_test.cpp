#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_virtio_test_split_ring(&fx.mem, i, 0);
    }
    hs_virtio_test_split_avail(&fx.mem, 4);
    hs_common_virtio_chain_t chains[4];
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chains[i]) == HS_COMMON_VIRTIO_OK);
    }
    hs_common_virtio_completion_t items[4];
    memset(items, 0, sizeof(items));
    for(uint32_t i = 0; i < 4; i++)
    {
        items[i].id = i; items[i].len = i + 1; items[i].ndescs = 1; items[i].seq = chains[i].seq;
    }
    bool notified = true;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, items, 2, true, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!notified);
    HS_VIRTIO_TEST_CHECK(q->used_idx == 2 && q->inuse == 2 && q->flags.notify_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3004) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x300c) == 1);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2000, HS_COMMON_VIRTIO_AVAIL_F_NO_INTERRUPT);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    HS_VIRTIO_TEST_CHECK(q->flags.notify_pending == 0);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2000, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &items[2], 2, false, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    HS_VIRTIO_TEST_CHECK(q->used_idx == 4 && q->inuse == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, items, 0, false, &notified) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(!notified);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx2, false, 4));
    hs_virtio_test_split_desc(&fx2.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_avail(&fx2.mem, 1);
    hs_virtio_test_split_ring(&fx2.mem, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chains[0]) == HS_COMMON_VIRTIO_OK);
    uint32_t writes = fx2.mem.write_log_count;
    memset(items, 0, sizeof(items));
    items[0].id = 0; items[1].id = 1; items[0].ndescs = 1; items[1].ndescs = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(fx2.q, items, 2, false, NULL) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1 && fx2.q->used_idx == 0 && fx2.mem.write_log_count == writes);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx2.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
