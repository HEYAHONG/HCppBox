#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_mem_init(&mem);
    hs_common_virtio_guest_mem_t gm;
    hs_common_virtio_guest_mem_init(&gm);
    hs_common_virtio_guest_mem_set_callbacks(&gm,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, &mem);
    hs_common_virtio_chain_t chain;
    memset(&chain, 0, sizeof(chain));
    chain.seg_count = 1;
    chain.segs[0].addr = 0x100;
    chain.segs[0].len = 16;
    chain.readable_len = 0x80000000ULL;
    chain.writable_len = 0;
    uint8_t buf[16] = { 0 };
    size_t actual = 99;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, 0, buf, 16, &actual) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(actual == 16);
    chain.segs[0].len = 0xffffffffu;
    chain.seg_count = 1;
    chain.readable_len = 0x100000000ULL;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, 0xffffff00ULL, buf, 0x200, &actual) == HS_COMMON_VIRTIO_ERR_RANGE);
    HS_VIRTIO_TEST_CHECK(actual == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, UINT64_MAX, buf, 1, &actual) == HS_COMMON_VIRTIO_ERR_RANGE);
    chain.segs[0].addr = UINT64_MAX;
    chain.segs[0].len = 2;
    chain.readable_len = 2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, 0, buf, 2, &actual) == HS_COMMON_VIRTIO_ERR_RANGE);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
