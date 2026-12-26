#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t offer, accept;
    hs_common_virtio_features_zero(&offer);
    hs_common_virtio_feature_set(&offer, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&offer, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_features_zero(&accept);
    hs_common_virtio_feature_set(&accept, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&accept, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &accept, true, 4));
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x6000, 32, 0x55,
            HS_COMMON_VIRTIO_DESC_F_AVAIL | HS_COMMON_VIRTIO_DESC_F_INDIRECT | HS_COMMON_VIRTIO_DESC_F_WRITE);
    hs_virtio_test_packed_desc(&fx.mem, 0x6000, 0, 0x6100, 2, 99, HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT);
    hs_virtio_test_packed_desc(&fx.mem, 0x6000, 1, 0x6200, 3, 88, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.id == 0x55 && chain.ndescs == 1 && chain.indirect == 1);
    HS_VIRTIO_TEST_CHECK(chain.seg_count == 2 && chain.readable_len == 3 && chain.writable_len == 2);
    HS_VIRTIO_TEST_CHECK(chain.segs[0].addr == 0x6100 && chain.segs[0].write == 1);
    HS_VIRTIO_TEST_CHECK(chain.segs[1].addr == 0x6200 && chain.segs[1].write == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->next_avail_off == 1 && fx.q->inuse == 1);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 2; c.ndescs = chain.ndescs; c.seq = chain.seq; c.has_write = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.q->next_used_off == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x100e) == 0x8082);
    hs_virtio_test_fixture_finish(&fx);

    hs_common_virtio_features_zero(&accept);
    hs_common_virtio_feature_set(&accept, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &accept, true, 4));
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 0, 0x6000, 16, 1,
            HS_COMMON_VIRTIO_DESC_F_AVAIL | HS_COMMON_VIRTIO_DESC_F_INDIRECT);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
