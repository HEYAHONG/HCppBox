#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t offer, accept;
    hs_common_virtio_features_zero(&offer);
    hs_common_virtio_feature_set(&offer, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_features_zero(&accept);
    hs_common_virtio_feature_set(&accept, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &accept, false, 4));
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x6000, 32, HS_COMMON_VIRTIO_DESC_F_INDIRECT, 0);
    hs_virtio_test_split_desc(&fx.mem, 0x6000, 0, 0x6100, 2, HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&fx.mem, 0x6000, 1, 0x6200, 3, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_virtio_test_split_avail(&fx.mem, 1);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(chain.indirect == 1 && chain.ndescs == 1 && chain.seg_count == 2);
    HS_VIRTIO_TEST_CHECK(chain.id == 0 && chain.readable_len == 2 && chain.writable_len == 3);
    HS_VIRTIO_TEST_CHECK(chain.segs[0].addr == 0x6100 && chain.segs[0].write == 0);
    HS_VIRTIO_TEST_CHECK(chain.segs[1].addr == 0x6200 && chain.segs[1].write == 1);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &accept, false, 4));
    hs_virtio_test_split_desc(&fx2.mem, 0x1000, 0, 0x6000, 16, HS_COMMON_VIRTIO_DESC_F_INDIRECT | HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&fx2.mem, 0x6000, 0, 0x6100, 4, 0, 0);
    hs_virtio_test_split_avail(&fx2.mem, 1);
    hs_virtio_test_split_ring(&fx2.mem, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
