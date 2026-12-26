#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    for(uint32_t i = 0; i < 2; i++)
    {
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000 + i * 16, 4, 10 + i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    }
    hs_common_virtio_chain_t chains[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[0]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[1]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chains[0].seq == 0 && chains[1].seq == 1);
    hs_common_virtio_completion_t c[2];
    memset(c, 0, sizeof(c));
    c[0].id = 10; c[0].len = 1; c[0].ndescs = 1; c[0].seq = 0;
    c[1].id = 11; c[1].len = 2; c[1].ndescs = 1; c[1].seq = 1;
    uint32_t base = fx.mem.write_log_count;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(fx.q, c, 2, true, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.q->next_used_off == 2 && fx.q->seq_complete == 2 && fx.q->inuse == 0);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_log_count == base + 6);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 4] == 0x1000 + 16 + 14);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 5] == 0x1000 + 14);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x100e) == 0x8080);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x101e) == 0x8080);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2002, HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(fx.q) == true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.q->next_used_off == 0 && fx.q->used_wrap == 1 && fx.q->seq_complete == 0 &&
                         fx.q->seq_next == 0 && fx.q->inuse == 0 && fx.q->flags.broken == 0);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 0, 0x4000, 4, 10, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chain) == HS_COMMON_VIRTIO_OK);
    c[0].id = 10; c[0].len = 1; c[0].ndescs = 1; c[0].seq = 5;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx2.q, &c[0], NULL) == HS_COMMON_VIRTIO_ERR_ORDER);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1 && fx2.q->next_used_off == 0);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
