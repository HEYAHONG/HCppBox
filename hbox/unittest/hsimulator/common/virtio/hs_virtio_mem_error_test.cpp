#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_mem_init(&mem);
    hs_common_virtio_guest_mem_t gm;
    hs_common_virtio_guest_mem_init(&gm);
    hs_common_virtio_guest_mem_set_callbacks(&gm,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, &mem);
    uint8_t buf[4] = { 0 };
    uint16_t v16 = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read(NULL, 0, buf, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write(NULL, 0, buf, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read(&gm, 0, NULL, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read(&gm, 0, NULL, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read(&gm, UINT64_MAX, buf, 2) == HS_COMMON_VIRTIO_ERR_RANGE);
    hs_common_virtio_guest_mem_t no_cb;
    hs_common_virtio_guest_mem_init(&no_cb);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read(&no_cb, 0, buf, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write(&no_cb, 0, buf, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    mem.fail_read_all = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read(&gm, 0, buf, 1) == HS_COMMON_VIRTIO_ERR_IO);
    mem.fail_read_all = 0;
    mem.fail_write_all = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_write(&gm, 0, buf, 1) == HS_COMMON_VIRTIO_ERR_IO);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u16(&gm, 0, false, NULL) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_read_u16(&gm, HS_VIRTIO_TEST_MEM_SIZE, false, &v16) == HS_COMMON_VIRTIO_ERR_IO);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
