#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_mem_init(&mem);
    hs_common_virtio_guest_mem_t gm;
    hs_common_virtio_guest_mem_init(&gm);
    hs_common_virtio_guest_mem_set_callbacks(&gm,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, &mem);
    uint8_t data[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write(&gm, 0x101, data, 8) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&mem, 0x101) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&mem, 0x108) == 8);
    uint64_t v = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u64(&gm, 0x103, false, &v) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v == 0x0000080706050403ULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write_u32(&gm, 0x203, false, 0xa1b2c3d4u) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&mem, 0x203) == 0xa1b2c3d4u);
    uint16_t v16 = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u16(&gm, 0x203, false, &v16) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v16 == 0xc3d4);
    HS_VIRTIO_TEST_CHECK(mem.write_calls == 2 && mem.read_calls == 2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
