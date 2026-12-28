#include "hs_usb_test_common.h"

static hs_common_usb_hid_mouse_t g_mouse;

static bool run(void)
{
    hs_common_usb_hid_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_init(&g_mouse, &cfg) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *dev = hs_common_usb_hid_mouse_device_get(&g_mouse);
    hs_common_usb_port_t port;
    HS_USB_TEST_CHECK(hs_common_usb_port_init(&port, 1) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_port_device_get(&port) == NULL);
    HS_USB_TEST_CHECK(hs_common_usb_port_attach(&port, dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_port_device_get(&port) == dev && port.flags.attached);
    HS_USB_TEST_CHECK(hs_common_usb_port_attach(&port, dev) == HS_COMMON_USB_ERR_BUSY);
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_move(&g_mouse, 1, 2));
    uint8_t report[8];
    size_t actual = 0;
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(dev, 0x81, report, 8, &actual) == HS_COMMON_USB_OK && actual == 4);
    HS_USB_TEST_CHECK(hs_common_usb_port_reset(&port) == HS_COMMON_USB_OK);
    hs_common_usb_device_t *rdev = dev;
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(rdev, 0x81, report, 8, &actual) == HS_COMMON_USB_ERR_NAK);
    HS_USB_TEST_CHECK(hs_common_usb_port_detach(&port) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(!port.flags.attached && hs_common_usb_port_device_get(&port) == NULL);
    HS_USB_TEST_CHECK(hs_common_usb_port_detach(&port) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_port_attach(NULL, dev) == HS_COMMON_USB_ERR_INVALID_ARG);
    hs_common_usb_hid_mouse_deinit(&g_mouse);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
