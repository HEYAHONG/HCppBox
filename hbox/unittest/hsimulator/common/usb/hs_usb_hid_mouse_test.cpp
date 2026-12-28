#include "hs_usb_test_common.h"

static hs_common_usb_hid_mouse_t g_mouse;

static bool ctrl(uint8_t bm, uint8_t req, uint16_t val, uint16_t idx, uint16_t len,
        uint8_t *data, size_t *actual)
{
    uint8_t setup[8];
    setup[0] = bm; setup[1] = req;
    hs_common_usb_store_le16(setup + 2, val);
    hs_common_usb_store_le16(setup + 4, idx);
    hs_common_usb_store_le16(setup + 6, len);
    return hs_common_usb_device_control(hs_common_usb_hid_mouse_device_get(&g_mouse),
            setup, data, len, actual) == HS_COMMON_USB_OK;
}

static bool run(void)
{
    hs_common_usb_hid_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_init(&g_mouse, &cfg) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *dev = hs_common_usb_hid_mouse_device_get(&g_mouse);
    uint8_t r[4];
    size_t actual = 0;
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 4, &actual) == HS_COMMON_USB_ERR_NAK);
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_event(&g_mouse, 0xff, 10, -5, 1));
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 8, &actual) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(actual == 4 && r[0] == 0x1f && r[1] == 10 && r[2] == (uint8_t)-5 && r[3] == 1);
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_move(&g_mouse, -2, 3));
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_button_set(&g_mouse, 0x01));
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_wheel(&g_mouse, -1));
    for(uint32_t i = 0; i < 3; i++)
    {
        HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 4, &actual) == HS_COMMON_USB_OK && actual == 4);
    }
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 4, &actual) == HS_COMMON_USB_ERR_NAK);
    uint8_t v = 0;
    HS_USB_TEST_CHECK(ctrl(0x21, HS_COMMON_USB_HID_REQ_SET_IDLE, 0x0500, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(ctrl(0xa1, HS_COMMON_USB_HID_REQ_GET_IDLE, 0, 0, 1, &v, &actual) && v == 5);
    HS_USB_TEST_CHECK(ctrl(0x21, HS_COMMON_USB_HID_REQ_SET_REPORT, 0x0200, 0, 1, &v, &actual) == false);
    HS_USB_TEST_CHECK(ctrl(0xa1, HS_COMMON_USB_HID_REQ_GET_REPORT, 0x0100, 0, 4, r, &actual) && actual == 4 && r[2] == 0);
    HS_USB_TEST_CHECK(!ctrl(0xa1, HS_COMMON_USB_HID_REQ_GET_REPORT, 0x0101, 0, 4, r, &actual));
    for(uint32_t i = 0; i < 8; i++)
    {
        HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_move(&g_mouse, 1, 1));
    }
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_move(&g_mouse, 1, 1) == false);
    HS_USB_TEST_CHECK(hs_common_usb_device_reset(dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_loop(&g_mouse) == HS_COMMON_USB_OK);
    hs_common_usb_hid_mouse_deinit(&g_mouse);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
