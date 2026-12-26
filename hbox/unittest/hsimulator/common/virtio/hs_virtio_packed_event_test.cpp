#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 8));
    hs_common_virtio_queue_t *q = fx.q;
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000 + i * 16, 4, i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    }
    hs_common_virtio_chain_t chains[4];
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chains[i]) == HS_COMMON_VIRTIO_OK);
    }
    hs_common_virtio_completion_t c[4];
    for(uint32_t i = 0; i < 4; i++)
    {
        memset(&c[i], 0, sizeof(c[i]));
        c[i].id = i; c[i].len = 4; c[i].ndescs = 1; c[i].seq = chains[i].seq;
    }
    bool notified = false;
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2002, HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c[0], &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    hs_common_virtio_device_interrupt_ack(&fx.dev.base, 1);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2002, HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DISABLE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c[1], &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!notified);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 0);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2002, HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DESC);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2000, 0x8000 | 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c[2], &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    HS_VIRTIO_TEST_CHECK(q->flags.signalled_used_valid == 1 && q->signalled_used == 3);
    hs_common_virtio_device_interrupt_ack(&fx.dev.base, 1);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2000, 0x8000 | 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c[3], &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!notified);
    HS_VIRTIO_TEST_CHECK(q->flags.signalled_used_valid == 1 && q->signalled_used == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 0);
    hs_virtio_test_fixture_finish(&fx);

    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 0, 0x4000, 4, 0, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chain) == HS_COMMON_VIRTIO_OK);
    memset(&c[0], 0, sizeof(c[0]));
    c[0].id = 0; c[0].len = 4; c[0].ndescs = 1; c[0].seq = chain.seq;
    hs_virtio_test_mem_store_u16(&fx2.mem, 0x2002, HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DESC);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx2.q, &c[0], &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
