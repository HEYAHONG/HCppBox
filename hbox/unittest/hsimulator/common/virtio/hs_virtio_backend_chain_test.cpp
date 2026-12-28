#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_mem_init(&mem);
    hs_common_virtio_guest_mem_t gm;
    hs_common_virtio_guest_mem_init(&gm);
    hs_common_virtio_guest_mem_set_callbacks(&gm,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, &mem);
    hs_virtio_test_mem_store_u8(&mem, 0x1000, 0xaa);
    hs_virtio_test_mem_store_u8(&mem, 0x1001, 0xbb);
    hs_virtio_test_mem_store_u8(&mem, 0x2000, 0xcc);
    hs_common_virtio_chain_t chain;
    memset(&chain, 0, sizeof(chain));
    chain.seg_count = 3;
    chain.segs[0].addr = 0x3000; chain.segs[0].len = 2; chain.segs[0].write = 0;
    chain.segs[1].addr = 0x2000; chain.segs[1].len = 1; chain.segs[1].write = 1;
    chain.segs[2].addr = 0x1000; chain.segs[2].len = 2; chain.segs[2].write = 0;
    chain.readable_len = 4;
    chain.writable_len = 1;
    chain.seg_count = 3;
    uint8_t out[4] = { 0 };
    size_t actual = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, 0, out, 4, &actual) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(actual == 4 && out[0] == 0 && out[2] == 0xaa && out[3] == 0xbb);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, 2, out, 2, &actual) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(out[0] == 0xaa && out[1] == 0xbb);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, 3, out, 2, &actual) == HS_COMMON_VIRTIO_ERR_RANGE);
    HS_VIRTIO_TEST_CHECK(actual == 0 && mem.read_calls == 3);
    uint8_t w = 0x5a;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_write(&chain, &gm, 0, &w, 1, &actual) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(mem.write_calls == 1 && hs_virtio_test_mem_load_u8(&mem, 0x2000) == 0x5a);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_write(&chain, &gm, 1, &w, 1, &actual) == HS_COMMON_VIRTIO_ERR_RANGE);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
