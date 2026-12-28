#include "hs_usb_test_common.h"

static hs_common_usb_hid_tablet_t g_tablet;

static bool run(void)
{
    hs_common_usb_hid_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_init(&g_tablet, &cfg) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *dev = hs_common_usb_hid_tablet_device_get(&g_tablet);
    uint8_t r[8];
    size_t actual = 0;
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 8, &actual) == HS_COMMON_USB_ERR_NAK);
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_event(&g_tablet, 0xff, 0x8000, 0x1234, -2));
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 8, &actual) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(actual == 6 && r[0] == 0x1f && r[1] == 0xff && r[2] == 0x7f && r[3] == 0x34 && r[4] == 0x12 && r[5] == (uint8_t)-2);
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_move(&g_tablet, 100, 200));
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_button_set(&g_tablet, 0x02));
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_wheel(&g_tablet, 3));
    for(uint32_t i = 0; i < 3; i++)
    {
        HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 8, &actual) == HS_COMMON_USB_OK && actual == 6);
    }
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, r, 8, &actual) == HS_COMMON_USB_ERR_NAK);
    for(uint32_t i = 0; i < 8; i++)
    {
        HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_move(&g_tablet, 1, 1));
    }
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_move(&g_tablet, 1, 1) == false);
    uint8_t setup[8] = {0xa1, HS_COMMON_USB_HID_REQ_GET_REPORT, 0x00, 0x01, 0, 0, 6, 0};
    HS_USB_TEST_CHECK(hs_common_usb_device_control(dev, setup, r, 6, &actual) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(actual == 6 && r[0] == 0x02);
    HS_USB_TEST_CHECK(hs_common_usb_device_reset(dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_loop(&g_tablet) == HS_COMMON_USB_OK);
    hs_common_usb_hid_tablet_deinit(&g_tablet);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
