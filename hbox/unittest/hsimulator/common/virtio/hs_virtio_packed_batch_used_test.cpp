#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    hs_common_virtio_queue_t *q = fx.q;
    for(uint32_t i = 0; i < 2; i++)
    {
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000, 4, 10 + i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    }
    hs_common_virtio_chain_t chains[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chains[0]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chains[1]) == HS_COMMON_VIRTIO_OK);
    q->next_used_off = 2;
    q->used_wrap = 1;
    hs_common_virtio_completion_t c[2];
    memset(c, 0, sizeof(c));
    c[0].id = 10; c[0].len = 1; c[0].ndescs = 1; c[0].seq = chains[0].seq;
    c[1].id = 11; c[1].len = 2; c[1].ndescs = 1; c[1].seq = chains[1].seq; c[1].has_write = 1;
    uint32_t base = fx.mem.write_log_count;
    bool notified = true;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, c, 2, true, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!notified);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_log_count == base + 6);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base] == 0x1000 + 2 * 16 + 8);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 2] == 0x1000 + 3 * 16 + 8);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 4] == 0x1000 + 3 * 16 + 14);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 5] == 0x1000 + 2 * 16 + 14);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x1000 + 3 * 16 + 14) == 0x8082);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x1000 + 2 * 16 + 14) == 0x8080);
    HS_VIRTIO_TEST_CHECK(q->next_used_off == 0 && q->used_wrap == 0 && q->inuse == 0);
    HS_VIRTIO_TEST_CHECK(q->flags.notify_pending == 1 && q->flags.notify_wrap_toggled == 1);
    HS_VIRTIO_TEST_CHECK(q->notify_old == 0 && q->notify_new == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 0);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2002, HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == true);
    HS_VIRTIO_TEST_CHECK(q->flags.notify_pending == 0 && q->flags.notify_wrap_toggled == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 1);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
