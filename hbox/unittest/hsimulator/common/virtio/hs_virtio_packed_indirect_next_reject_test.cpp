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
    hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x6000, 16, 1,
            HS_COMMON_VIRTIO_DESC_F_AVAIL | HS_COMMON_VIRTIO_DESC_F_INDIRECT | HS_COMMON_VIRTIO_DESC_F_NEXT);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx);

    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &accept, true, 4));
    uint16_t av = HS_COMMON_VIRTIO_DESC_F_AVAIL;
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 0, 0x5000, 2, 1, av | HS_COMMON_VIRTIO_DESC_F_NEXT);
    hs_virtio_test_packed_desc(&fx2.mem, 0x1000, 1, 0x6000, 16, 2, av | HS_COMMON_VIRTIO_DESC_F_INDIRECT);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx2.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(fx2.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
