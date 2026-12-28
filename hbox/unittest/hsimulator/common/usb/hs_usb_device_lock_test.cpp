#include "hs_usb_test_common.h"

typedef struct dummy_state
{
    uint32_t control_calls;
    uint32_t in_calls;
    uint32_t out_calls;
    uint32_t reset_calls;
    uint32_t loop_calls;
    uint32_t lock_depth_errors;
    hs_usb_test_lock_t *lock;
} dummy_state_t;

static dummy_state_t g_dummy;

static hs_common_usb_error_t dummy_desc(hs_common_usb_device_t *dev, uint8_t type,
        uint8_t index, const uint8_t **data, size_t *len)
{
    (void)dev; (void)type; (void)index; (void)data; (void)len;
    return HS_COMMON_USB_ERR_NOT_SUPPORTED;
}

static hs_common_usb_error_t dummy_control(hs_common_usb_device_t *dev,
        const hs_common_usb_setup_t *setup, uint8_t *data, size_t capacity, size_t *actual)
{
    (void)dev; (void)setup; (void)data; (void)capacity;
    if(g_dummy.lock->depth != 1) g_dummy.lock_depth_errors++;
    g_dummy.control_calls++;
    *actual = 0;
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t dummy_in(hs_common_usb_device_t *dev, uint8_t ep,
        uint8_t *buf, size_t max_len, size_t *actual)
{
    (void)dev; (void)ep;
    if(g_dummy.lock->depth != 1) g_dummy.lock_depth_errors++;
    g_dummy.in_calls++;
    memset(buf, 0x5a, max_len);
    *actual = max_len;
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t dummy_out(hs_common_usb_device_t *dev, uint8_t ep,
        const uint8_t *buf, size_t len, size_t *actual)
{
    (void)dev; (void)ep; (void)buf;
    if(g_dummy.lock->depth != 1) g_dummy.lock_depth_errors++;
    g_dummy.out_calls++;
    *actual = len;
    return HS_COMMON_USB_OK;
}

static void dummy_reset(hs_common_usb_device_t *dev)
{
    (void)dev;
    if(g_dummy.lock->depth != 1) g_dummy.lock_depth_errors++;
    g_dummy.reset_calls++;
}

static hs_common_usb_error_t dummy_loop(hs_common_usb_device_t *dev)
{
    (void)dev;
    if(g_dummy.lock->depth != 1) g_dummy.lock_depth_errors++;
    g_dummy.loop_calls++;
    return HS_COMMON_USB_OK;
}

static const hs_common_usb_device_ops_t g_dummy_ops = {
    dummy_desc, dummy_control, dummy_in, dummy_out, dummy_reset, dummy_loop
};

static bool run(void)
{
    hs_common_usb_device_t dev;
    hs_common_usb_device_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ops = &g_dummy_ops;
    cfg.speed = HS_COMMON_USB_SPEED_HIGH;
    cfg.lock.lock = hs_usb_test_lock_cb;
    cfg.lock.unlock = NULL;
    HS_USB_TEST_CHECK(hs_common_usb_device_init(&dev, &cfg) == HS_COMMON_USB_ERR_INVALID_ARG);
    hs_usb_test_lock_t lock;
    hs_usb_test_lock_init(&lock);
    g_dummy.lock = &lock;
    memset(&g_dummy, 0, sizeof(g_dummy));
    g_dummy.lock = &lock;
    hs_usb_test_lock_get(&lock, &cfg.lock);
    HS_USB_TEST_CHECK(hs_common_usb_device_init(&dev, &cfg) == HS_COMMON_USB_OK);
    uint8_t setup[8] = {0x40, 0x01, 0, 0, 0, 0, 0, 0};
    size_t actual = 0;
    HS_USB_TEST_CHECK(hs_common_usb_device_control(&dev, setup, NULL, 0, &actual) == HS_COMMON_USB_OK);
    uint8_t buf[8];
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_in(&dev, 0x81, buf, 8, &actual) == HS_COMMON_USB_OK && actual == 8);
    HS_USB_TEST_CHECK(hs_common_usb_device_endpoint_out(&dev, 0x01, buf, 8, &actual) == HS_COMMON_USB_OK && actual == 8);
    HS_USB_TEST_CHECK(hs_common_usb_device_reset(&dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_device_loop(&dev) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(g_dummy.control_calls == 1 && g_dummy.in_calls == 1 && g_dummy.out_calls == 1);
    HS_USB_TEST_CHECK(g_dummy.reset_calls == 1 && g_dummy.loop_calls == 1);
    HS_USB_TEST_CHECK(g_dummy.lock_depth_errors == 0);
    HS_USB_TEST_CHECK(lock.depth == 0 && lock.max_depth == 1 && lock.nested_errors == 0 && lock.unlock_errors == 0);
    hs_common_usb_device_deinit(&dev);
    hs_common_usb_device_deinit(&dev);
    HS_USB_TEST_CHECK(hs_common_usb_device_loop(&dev) == HS_COMMON_USB_ERR_STATE);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
