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

static bool run(void)
{
    hs_common_usb_hid_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &cfg) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *dev = hs_common_usb_hid_keyboard_device_get(&g_kbd);
    uint8_t buf[256];
    size_t actual = 0;
    memset(buf, 0, sizeof(buf));
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0100, 0, 18, buf, &actual));
    HS_USB_TEST_CHECK(actual == 18 && buf[0] == 18 && buf[1] == 1 && buf[8] == 0x53 && buf[9] == 0x48 && buf[10] == 1 && buf[11] == 0);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0200, 0, 34, buf, &actual));
    HS_USB_TEST_CHECK(actual == 34 && buf[0] == 9 && buf[1] == 2 && buf[2] == 34 && buf[4] == 1);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0300, 0, 4, buf, &actual));
    HS_USB_TEST_CHECK(actual == 4 && buf[0] == 4 && buf[1] == 3 && buf[3] == 4);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0302, 0, 32, buf, &actual));
    HS_USB_TEST_CHECK(actual == 32 && buf[1] == 3);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0600, 0, 10, buf, &actual));
    HS_USB_TEST_CHECK(actual == 10 && buf[0] == 10 && buf[1] == 6 && buf[7] == 64);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0700, 0, 34, buf, &actual));
    HS_USB_TEST_CHECK(actual == 34 && buf[1] == 7);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x2100, 0, 9, buf, &actual));
    HS_USB_TEST_CHECK(actual == 9 && buf[1] == 0x21);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x2200, 0, 63, buf, &actual));
    HS_USB_TEST_CHECK(actual == 63 && buf[0] == 0x05 && buf[1] == 0x01);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0100, 0, 8, buf, &actual));
    HS_USB_TEST_CHECK(actual == 8);
    HS_USB_TEST_CHECK(!ctrl(0x80, HS_COMMON_USB_REQ_GET_DESCRIPTOR, 0x0f00, 0, 18, buf, &actual));

    HS_USB_TEST_CHECK(!ctrl(0x00, HS_COMMON_USB_REQ_SET_ADDRESS, 0x0100, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(dev->address == 0);
    HS_USB_TEST_CHECK(ctrl(0x00, HS_COMMON_USB_REQ_SET_ADDRESS, 5, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(dev->address == 5);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_CONFIGURATION, 0, 0, 1, buf, &actual) && actual == 1 && buf[0] == 0);
    HS_USB_TEST_CHECK(ctrl(0x00, HS_COMMON_USB_REQ_SET_CONFIGURATION, 1, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(dev->configuration == 1);
    HS_USB_TEST_CHECK(!ctrl(0x00, HS_COMMON_USB_REQ_SET_CONFIGURATION, 2, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_CONFIGURATION, 0, 0, 1, buf, &actual) && buf[0] == 1);
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_STATUS, 0, 0, 2, buf, &actual) && actual == 2 && buf[0] == 0);
    HS_USB_TEST_CHECK(ctrl(0x00, HS_COMMON_USB_REQ_SET_FEATURE, HS_COMMON_USB_FEATURE_DEVICE_REMOTE_WAKEUP, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(ctrl(0x80, HS_COMMON_USB_REQ_GET_STATUS, 0, 0, 2, buf, &actual) && (buf[0] & 2) != 0);
    HS_USB_TEST_CHECK(ctrl(0x00, HS_COMMON_USB_REQ_CLEAR_FEATURE, HS_COMMON_USB_FEATURE_DEVICE_REMOTE_WAKEUP, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(ctrl(0x02, HS_COMMON_USB_REQ_SET_FEATURE, HS_COMMON_USB_FEATURE_ENDPOINT_HALT, 0x0081, 0, NULL, &actual));
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_halt_get(dev, 0x81));
    HS_USB_TEST_CHECK(ctrl(0x82, HS_COMMON_USB_REQ_GET_STATUS, 0, 0x0081, 2, buf, &actual) && (buf[0] & 1) != 0);
    HS_USB_TEST_CHECK(ctrl(0x02, HS_COMMON_USB_REQ_CLEAR_FEATURE, HS_COMMON_USB_FEATURE_ENDPOINT_HALT, 0x0081, 0, NULL, &actual));
    HS_USB_TEST_CHECK(ctrl(0x81, HS_COMMON_USB_REQ_GET_INTERFACE, 0, 0, 1, buf, &actual) && actual == 1 && buf[0] == 0);
    HS_USB_TEST_CHECK(ctrl(0x01, HS_COMMON_USB_REQ_SET_INTERFACE, 0, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(!ctrl(0x01, HS_COMMON_USB_REQ_SET_INTERFACE, 1, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(!ctrl(0x00, HS_COMMON_USB_REQ_SET_DESCRIPTOR, 0, 0, 0, NULL, &actual));
    HS_USB_TEST_CHECK(hs_common_usb_device_loop(dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_device_reset(dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(dev->address == 0 && dev->configuration == 0);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
