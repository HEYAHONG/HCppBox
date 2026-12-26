#include "hs_virtio_test_common.h"

static bool run(void)
{
    uint64_t le = hs_common_virtio_cpu_to_le64(0x0102030405060708ULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_le64_to_cpu(le) == 0x0102030405060708ULL);
    uint8_t buf[8];
    hs_common_virtio_encode_u64(buf, 0x0102030405060708ULL, false);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0x08 && buf[7] == 0x01);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(buf, false) == 0x0102030405060708ULL);
    hs_common_virtio_encode_u64(buf, 0x0102030405060708ULL, true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(buf, true) == 0x0102030405060708ULL);
    hs_common_virtio_barrier();
    hs_common_virtio_read_barrier();
    hs_common_virtio_write_barrier();
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_align_up_u32(1, 8) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_align_up_u32(8, 8) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_range_valid(UINT64_MAX - 3, 3));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_range_valid(UINT64_MAX - 2, 3));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_need_event((uint16_t)0xfffe, 2, (uint16_t)0xfffe));
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
