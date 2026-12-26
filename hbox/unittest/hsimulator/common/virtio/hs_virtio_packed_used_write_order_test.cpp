#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    for(uint32_t i = 0; i < 2; i++)
    {
        hs_virtio_test_packed_desc(&fx.mem, 0x1000, i, 0x4000 + i * 16, 8, 0x20 + i, HS_COMMON_VIRTIO_DESC_F_AVAIL);
    }
    hs_common_virtio_chain_t chains[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[0]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chains[1]) == HS_COMMON_VIRTIO_OK);
    uint32_t base = fx.mem.write_log_count;
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = 0x20; c.len = 4; c.ndescs = 1; c.seq = chains[0].seq; c.has_write = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_log_count == base + 3);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base] == 0x1008 && fx.mem.write_len_log[base] == 4);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 1] == 0x100c && fx.mem.write_len_log[base + 1] == 2);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 2] == 0x100e && fx.mem.write_len_log[base + 2] == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x100e) == 0x8080);
    c.id = 0x21; c.len = 7; c.seq = chains[1].seq; c.has_write = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x101e) == 0x8082);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&fx.mem, 0x1010) == 0x4010);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
