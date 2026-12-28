#include "hs_usb_test_common.h"

static bool run(void)
{
    uint8_t b[8];
    memset(b, 0, sizeof(b));
    hs_common_usb_store_le16(b, 0x1234);
    HS_USB_TEST_CHECK(b[0] == 0x34 && b[1] == 0x12);
    hs_common_usb_store_le32(b, 0x89abcdefu);
    HS_USB_TEST_CHECK(hs_common_usb_load_le32(b) == 0x89abcdefu);
    hs_common_usb_store_le64(b, 0x0123456789abcdefull);
    HS_USB_TEST_CHECK(hs_common_usb_load_le64(b) == 0x0123456789abcdefull);
    HS_USB_TEST_CHECK(hs_common_usb_range_valid(0, 1));
    HS_USB_TEST_CHECK(!hs_common_usb_range_valid(UINT64_MAX, 1));
    HS_USB_TEST_CHECK(hs_common_usb_width_valid(1) && hs_common_usb_width_valid(8));
    HS_USB_TEST_CHECK(!hs_common_usb_width_valid(3));
    HS_USB_TEST_CHECK(hs_common_usb_access_aligned(4, 4));
    HS_USB_TEST_CHECK(!hs_common_usb_access_aligned(2, 4));

    hs_usb_test_mem_t mem;
    hs_usb_test_mem_init(&mem);
    hs_common_usb_guest_mem_t gm = hs_usb_test_guest_mem(&mem);
    uint8_t w[4] = {1, 2, 3, 4};
    uint8_t r[4] = {0, 0, 0, 0};
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_write(&gm, 0x100, w, 4) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_read(&gm, 0x100, r, 4) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(memcmp(r, w, 4) == 0);
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_write_u16(&gm, 0x200, 0x5566) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_read_u32(&gm, 0x200, (uint32_t *)r) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_load_le32(r) == 0x5566u);
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_write_u64(&gm, 0x300, 0x1122334455667788ull) == HS_COMMON_USB_OK);
    uint64_t v64 = 0;
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_read_u64(&gm, 0x300, &v64) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(v64 == 0x1122334455667788ull);
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_read(&gm, 0x100, r, 0) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_read(NULL, 0, r, 1) == HS_COMMON_USB_ERR_INVALID_ARG);
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_read(&gm, UINT64_MAX, r, 2) == HS_COMMON_USB_ERR_RANGE);
    mem.fail_read = 1;
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_read(&gm, 0x100, r, 1) == HS_COMMON_USB_ERR_IO);
    mem.fail_read = 0;
    mem.fail_write = 1;
    HS_USB_TEST_CHECK(hs_common_usb_guest_mem_write(&gm, 0x100, w, 1) == HS_COMMON_USB_ERR_IO);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
