#include "hs_virtio_test_common.h"

static void fill_four(hs_virtio_test_fixture_t *fx, uint16_t avail_idx)
{
    hs_virtio_test_split_desc(&fx->mem, 0x1000, 0, 0x4000, 2, 0, 0);
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_virtio_test_split_ring(&fx->mem, i, 0);
    }
    hs_virtio_test_split_avail(&fx->mem, avail_idx);
}

static bool run(void)
{
    hs_common_virtio_chain_t chains[4];
    hs_common_virtio_chain_t chain;
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        fill_four(&fx, 4);
        for(uint32_t i = 0; i < 4; i++)
        {
            HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[i]) == HS_COMMON_VIRTIO_OK);
        }
        HS_VIRTIO_TEST_CHECK(fx.q->inuse == 4);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_EMPTY);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chains[0].id; c.len = 1; c.ndescs = chains[0].ndescs; c.seq = chains[0].seq;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(fx.q->inuse == 3);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 5);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        fill_four(&fx, 4);
        for(uint32_t i = 0; i < 4; i++)
        {
            HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[i]) == HS_COMMON_VIRTIO_OK);
        }
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 5);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        fill_four(&fx, 4);
        for(uint32_t i = 0; i < 4; i++)
        {
            HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[i]) == HS_COMMON_VIRTIO_OK);
        }
        hs_common_virtio_queue_cursor_t cur;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(fx.q, &cur) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(fx.q, &cur, &chain) == HS_COMMON_VIRTIO_ERR_EMPTY);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 5);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_next_locked(fx.q, &cur, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
