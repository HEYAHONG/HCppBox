#include "hs_usb_test_common.h"

static hs_common_usb_hid_keyboard_t g_kbd;
static hs_common_usb_hid_mouse_t g_mouse;
static hs_common_usb_hid_tablet_t g_tablet;

static bool check_desc(hs_common_usb_device_t *dev, uint8_t rl)
{
    const uint8_t *d = NULL;
    size_t l = 0;
    HS_USB_TEST_CHECK(dev->ops->descriptor_get(dev, HS_COMMON_USB_DESC_DEVICE, 0, &d, &l) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(l == 18 && d[0] == 18 && d[1] == 1 && d[7] == 64);
    HS_USB_TEST_CHECK(dev->ops->descriptor_get(dev, HS_COMMON_USB_DESC_CONFIG, 0, &d, &l) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(l == 34 && d[0] == 9 && d[1] == 2 && d[2] == 34 && d[4] == 1);
    HS_USB_TEST_CHECK(d[9] == 9 && d[10] == 4 && d[11] == 0 && d[12] == 0 && d[13] == 1 && d[14] == 3);
    HS_USB_TEST_CHECK(d[18] == 9 && d[19] == 0x21 && d[24] == 0x22 && d[25] == rl && d[26] == 0);
    HS_USB_TEST_CHECK(d[27] == 7 && d[28] == 5 && d[29] == 0x81 && d[30] == 3 && d[31] == 8 && d[32] == 0 && d[33] == 7);
    HS_USB_TEST_CHECK(dev->ops->descriptor_get(dev, HS_COMMON_USB_DESC_REPORT, 0, &d, &l) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(l == rl && d[0] == 0x05 && d[l - 1] == 0xc0);
    return true;
}

static bool run(void)
{
    hs_common_usb_hid_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &cfg) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_init(&g_mouse, &cfg) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_hid_tablet_init(&g_tablet, &cfg) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(check_desc(hs_common_usb_hid_keyboard_device_get(&g_kbd), 63));
    HS_USB_TEST_CHECK(check_desc(hs_common_usb_hid_mouse_device_get(&g_mouse), 52));
    HS_USB_TEST_CHECK(check_desc(hs_common_usb_hid_tablet_device_get(&g_tablet), 74));
    const uint8_t *d = NULL;
    size_t l = 0;
    hs_common_usb_device_t *td = hs_common_usb_hid_tablet_device_get(&g_tablet);
    HS_USB_TEST_CHECK(td->ops->descriptor_get(td, HS_COMMON_USB_DESC_CONFIG, 0, &d, &l) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(d[15] == 0 && d[16] == 0 && d[17] == 0);
    hs_common_usb_device_t *kd = hs_common_usb_hid_keyboard_device_get(&g_kbd);
    HS_USB_TEST_CHECK(kd->ops->descriptor_get(kd, HS_COMMON_USB_DESC_CONFIG, 0, &d, &l) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(d[15] == 1 && d[16] == 1 && d[17] == 0);
    HS_USB_TEST_CHECK(kd->ops->descriptor_get(kd, 0x99, 0, &d, &l) == HS_COMMON_USB_ERR_STALL);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    hs_common_usb_hid_mouse_deinit(&g_mouse);
    hs_common_usb_hid_tablet_deinit(&g_tablet);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
