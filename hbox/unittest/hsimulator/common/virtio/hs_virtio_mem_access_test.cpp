#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_mem_init(&mem);
    hs_common_virtio_guest_mem_t gm;
    hs_common_virtio_guest_mem_init(&gm);
    hs_common_virtio_guest_mem_set_callbacks(&gm,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, &mem);
    uint8_t buf[8] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write(&gm, 0x100, buf, 8) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(mem.write_calls == 1);
    memset(buf, 0, sizeof(buf));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read(&gm, 0x100, buf, 8) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(mem.read_calls == 1 && memcmp(buf, "\x11\x22\x33\x44\x55\x66\x77\x88", 8) == 0);
    uint16_t v16 = 0;
    uint32_t v32 = 0;
    uint64_t v64 = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u16(&gm, 0x100, false, &v16) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v16 == 0x2211);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u32(&gm, 0x100, false, &v32) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v32 == 0x44332211u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u64(&gm, 0x100, false, &v64) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v64 == 0x8877665544332211ULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write_u16(&gm, 0x200, false, 0xbeef) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&mem, 0x200) == 0xbeef);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write_u32(&gm, 0x204, false, 0x12345678u) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&mem, 0x204) == 0x12345678u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write_u64(&gm, 0x208, false, 0x1122334455667788ULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&mem, 0x208) == 0x1122334455667788ULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u16(&gm, 0x200, true, &v16) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(v16 == 0xbeef);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
