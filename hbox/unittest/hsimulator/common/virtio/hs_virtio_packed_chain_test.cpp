#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    uint16_t av = HS_COMMON_VIRTIO_DESC_F_AVAIL;
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x5000, 2, 1, av | HS_COMMON_VIRTIO_DESC_F_NEXT);
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 1, 0x5100, 3, 2, av | HS_COMMON_VIRTIO_DESC_F_NEXT);
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 2, 0x5200, 4, 3, av);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.id == 3 && chain.ndescs == 3 && chain.seg_count == 3);
    HS_VIRTIO_TEST_CHECK(chain.readable_len == 9 && fx.q->next_avail_off == 3);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 9; c.ndescs = 3; c.seq = chain.seq;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.q->next_used_off == 3 && fx.q->inuse == 0);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 0, 0x5000, 2, 1, av | HS_COMMON_VIRTIO_DESC_F_NEXT);
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 1, 0x5100, 2, 2, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx2);

    hs_virtio_test_fixture_t fx3;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx3, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_virtio_test_packed_desc(&fx3.mem, 0x1000, i, 0x5000 + i * 16, 2, i, av | HS_COMMON_VIRTIO_DESC_F_NEXT);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx3.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx3.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx3);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
