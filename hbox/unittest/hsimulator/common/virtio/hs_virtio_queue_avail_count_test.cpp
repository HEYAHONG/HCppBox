#include "hs_virtio_test_common.h"

static bool run(void)
{
    uint32_t count = 99;
    bool has = true;
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_common_virtio_queue_t *q = fx.q;
        hs_virtio_test_split_avail(&fx.mem, 3);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 10, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 3);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 2, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 2);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 0, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 0);
        q->inuse = 4;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 10, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 3 && q->flags.broken == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_has_avail_locked(q, &has) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(has);
        q->last_avail_idx = 0xfffe;
        hs_virtio_test_split_avail(&fx.mem, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 10, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 3);
        hs_virtio_test_split_avail(&fx.mem, 0xfffe);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_has_avail_locked(q, &has) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(!has);
        hs_common_virtio_queue_disable_locked(q);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 10, &count) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(q->flags.broken == 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_avail(&fx.mem, 5);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(fx.q, 10, &count) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_common_virtio_features_t f;
        hs_common_virtio_features_zero(&f);
        hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
        hs_common_virtio_queue_t *q = fx.q;
        for(uint32_t i = 0; i < 3; i++)
        {
            hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000, 4, i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
        }
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 10, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 3);
        q->inuse = 4;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 10, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 3 && q->flags.broken == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(q, 1, &count) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(count == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_has_avail_locked(q, &has) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(has);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_common_virtio_features_t f;
        hs_common_virtio_features_zero(&f);
        hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0,
                HS_COMMON_VIRTIO_DESC_F_AVAIL | HS_COMMON_VIRTIO_DESC_F_NEXT);
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, 1, 0x4100, 4, 1, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_avail_count_locked(fx.q, 10, &count) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
