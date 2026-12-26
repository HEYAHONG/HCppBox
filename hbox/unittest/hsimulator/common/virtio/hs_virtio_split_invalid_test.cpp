#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_chain_t chain;
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_common_virtio_queue_disable_locked(fx.q);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 7);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_avail(&fx.mem, 5);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        fx.mem.fail_read_at_addr = 1;
        fx.mem.fail_read_addr = 0x2002;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_IO);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
        hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&fx.mem, 1);
        hs_virtio_test_split_ring(&fx.mem, 0, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
        fx.mem.fail_write_at_addr = 1;
        fx.mem.fail_write_addr = 0x3004;
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id; c.len = 2; c.ndescs = chain.ndescs; c.seq = chain.seq;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_ERR_IO);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
