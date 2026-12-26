#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_chain_t chains[4];
    hs_common_virtio_chain_t chain;
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
        for(uint32_t i = 0; i < 4; i++)
        {
            hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000, 4, i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
            HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[i]) == HS_COMMON_VIRTIO_OK);
        }
        HS_VIRTIO_TEST_CHECK(fx.q->inuse == 4);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_EMPTY);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
        for(uint32_t i = 0; i < 4; i++)
        {
            hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000, 4, i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
            HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[i]) == HS_COMMON_VIRTIO_OK);
        }
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 9, HS_COMMON_VIRTIO_DESC_F_USED);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
        for(uint32_t i = 0; i < 4; i++)
        {
            hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000, 4, i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
            HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[i]) == HS_COMMON_VIRTIO_OK);
        }
        hs_common_virtio_queue_cursor_t cur;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(fx.q, &cur) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(fx.q, &cur, &chain) == HS_COMMON_VIRTIO_ERR_EMPTY);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 9, HS_COMMON_VIRTIO_DESC_F_USED);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(fx.q, &cur, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, HS_COMMON_VIRTIO_DESC_F_AVAIL);
        fx.mem.fail_read_at_addr = 1;
        fx.mem.fail_read_addr = 0x1000 + 14;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_IO);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
