#include "hs_usb_test_common.h"

static hs_common_usb_hid_keyboard_t g_kbd;

static bool ctrl(uint8_t bm, uint8_t req, uint16_t val, uint16_t idx, uint16_t len,
        uint8_t *data, size_t *actual)
{
    uint8_t setup[8];
    setup[0] = bm; setup[1] = req;
    hs_common_usb_store_le16(setup + 2, val);
    hs_common_usb_store_le16(setup + 4, idx);
    hs_common_usb_store_le16(setup + 6, len);
    return hs_common_usb_device_control(hs_common_usb_hid_keyboard_device_get(&g_kbd),
            setup, data, len, actual) == HS_COMMON_USB_OK;
}

static bool pop(uint8_t r[8], size_t *actual)
{
    return hs_common_usb_device_endpoint_in(hs_common_usb_hid_keyboard_device_get(&g_kbd),
            0x81, r, 8, actual) == HS_COMMON_USB_OK;
}

static bool run(void)
{
    hs_common_usb_hid_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &cfg) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *dev = hs_common_usb_hid_keyboard_device_get(&g_kbd);
    uint8_t r[8];
    size_t actual = 0;
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 8, &actual) == HS_COMMON_USB_ERR_NAK);
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, 0x04, true));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, 0x04, true));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, 0xe1, true));
    HS_USB_TEST_CHECK(pop(r, &actual) && actual == 8 && r[0] == 0x00 && r[2] == 0x04);
    HS_USB_TEST_CHECK(pop(r, &actual) && actual == 8 && r[0] == 0x02 && r[2] == 0x04);
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, 0x04, false));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, 0xe1, false));
    HS_USB_TEST_CHECK(pop(r, &actual) && r[0] == 0x02 && r[2] == 0x00);
    HS_USB_TEST_CHECK(pop(r, &actual) && r[0] == 0x00 && r[2] == 0x00);
    for(uint8_t k = 0; k < 8; k++)
    {
        HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, (uint8_t)(0x10 + k), true));
    }
    HS_USB_TEST_CHECK(g_kbd.hid.queue_count == 6);
    HS_USB_TEST_CHECK(pop(r, &actual) && r[2] == 0x10 && r[7] == 0x00);
    for(uint32_t i = 0; i < 5; i++)
    {
        HS_USB_TEST_CHECK(pop(r, &actual));
    }
    HS_USB_TEST_CHECK(r[2] == 0x10 && r[7] == 0x15);
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_release_all(&g_kbd));
    HS_USB_TEST_CHECK(pop(r, &actual) && r[0] == 0 && r[2] == 0 && r[7] == 0);
    HS_USB_TEST_CHECK(pop(r, &actual) == false);
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, 0x20, true));
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 4, &actual) == HS_COMMON_USB_ERR_STALL);
    HS_USB_TEST_CHECK(pop(r, &actual));

    uint8_t led = 0x07;
    HS_USB_TEST_CHECK(ctrl(0x21, HS_COMMON_USB_HID_REQ_SET_REPORT, 0x0200, 0, 1, &led, &actual));
    HS_USB_TEST_CHECK(g_kbd.hid.leds == 0x07);
    HS_USB_TEST_CHECK(ctrl(0x21, HS_COMMON_USB_HID_REQ_SET_IDLE, 0x1234, 0, 0, NULL, &actual) && g_kbd.hid.idle == 0x12);
    uint8_t v = 0;
    HS_USB_TEST_CHECK(ctrl(0xa1, HS_COMMON_USB_HID_REQ_GET_IDLE, 0, 0, 1, &v, &actual) && v == 0x12);
    HS_USB_TEST_CHECK(ctrl(0x21, HS_COMMON_USB_HID_REQ_SET_PROTOCOL, 1, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(ctrl(0xa1, HS_COMMON_USB_HID_REQ_GET_PROTOCOL, 0, 0, 1, &v, &actual) && v == 1);
    HS_USB_TEST_CHECK(!ctrl(0x21, HS_COMMON_USB_HID_REQ_SET_PROTOCOL, 2, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(ctrl(0xa1, HS_COMMON_USB_HID_REQ_GET_REPORT, 0x0100, 0, 8, r, &actual) && actual == 8);
    HS_USB_TEST_CHECK(ctrl(0xa1, HS_COMMON_USB_HID_REQ_GET_REPORT, 0x0100, 0, 0, NULL, &actual) && actual == 0);
    HS_USB_TEST_CHECK(!ctrl(0x21, HS_COMMON_USB_HID_REQ_GET_REPORT, 0x0100, 0, 8, r, &actual));
    HS_USB_TEST_CHECK(hs_common_usb_device_reset(dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(g_kbd.hid.queue_count == 0 && g_kbd.hid.protocol == 0 && g_kbd.hid.idle == 0 && g_kbd.hid.leds == 0);
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_loop(&g_kbd) == HS_COMMON_USB_OK);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
