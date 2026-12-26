#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_virtio_test_split_desc(&fx.mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_avail(&fx.mem, 1);
    hs_virtio_test_split_ring(&fx.mem, 0, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_OK);
    uint32_t base = fx.mem.write_log_count;
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 7; c.ndescs = chain.ndescs; c.seq = chain.seq;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_log_count == base + 3);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base] == 0x3004 && fx.mem.write_len_log[base] == 4);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 1] == 0x3008 && fx.mem.write_len_log[base + 1] == 4);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 2] == 0x3002 && fx.mem.write_len_log[base + 2] == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3004) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3008) == 7);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == 1);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
