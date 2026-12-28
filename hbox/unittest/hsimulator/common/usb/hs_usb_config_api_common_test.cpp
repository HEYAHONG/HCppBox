#include "hs_usb_test_common.h"

static hs_usb_test_mem_t g_mem;
static hs_usb_test_lock_t g_lock;
static uint8_t g_usr;

static hs_common_usb_error_t g_desc_cb(hs_common_usb_device_t *dev,
        uint8_t type, uint8_t index, const uint8_t **data, size_t *len)
{
    (void)dev;
    (void)type;
    (void)index;
    (void)data;
    (void)len;
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t g_control_cb(hs_common_usb_device_t *dev,
        const hs_common_usb_setup_t *setup, uint8_t *data,
        size_t capacity, size_t *actual)
{
    (void)dev;
    (void)setup;
    (void)data;
    (void)capacity;
    (void)actual;
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t g_ep_in_cb(hs_common_usb_device_t *dev,
        uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual)
{
    (void)dev;
    (void)ep_addr;
    (void)buf;
    (void)max_len;
    (void)actual;
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t g_ep_out_cb(hs_common_usb_device_t *dev,
        uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual)
{
    (void)dev;
    (void)ep_addr;
    (void)buf;
    (void)len;
    (void)actual;
    return HS_COMMON_USB_OK;
}

static void g_reset_cb(hs_common_usb_device_t *dev)
{
    (void)dev;
}

static hs_common_usb_error_t g_loop_cb(hs_common_usb_device_t *dev)
{
    (void)dev;
    return HS_COMMON_USB_OK;
}

static bool test_guest_mem_and_lock(void)
{
    static hs_common_usb_guest_mem_t mem;
    memset(&mem, 0x5a, sizeof(mem));
    hs_common_usb_guest_mem_init(&mem);
    bool (*read_cb)(void *, uint64_t, uint8_t *, size_t) = hs_usb_test_mem_read_cb;
    bool (*write_cb)(void *, uint64_t, const uint8_t *, size_t) =
            hs_usb_test_mem_write_cb;
    void *usr = &g_usr;
    hs_common_usb_guest_mem_callbacks_get(&mem, &read_cb, &write_cb, &usr);
    HS_USB_TEST_CHECK(read_cb == NULL && write_cb == NULL && usr == NULL);
    hs_usb_test_mem_init(&g_mem);
    hs_common_usb_guest_mem_callbacks_set(&mem, hs_usb_test_mem_read_cb,
            hs_usb_test_mem_write_cb, &g_mem);
    hs_common_usb_guest_mem_callbacks_get(&mem, &read_cb, &write_cb, &usr);
    HS_USB_TEST_CHECK(read_cb == hs_usb_test_mem_read_cb &&
            write_cb == hs_usb_test_mem_write_cb && usr == &g_mem);

    static hs_common_usb_lock_t lock;
    memset(&lock, 0x5a, sizeof(lock));
    hs_common_usb_lock_init(&lock);
    void (*lock_cb)(hs_common_usb_lock_t *) = hs_usb_test_lock_cb;
    void (*unlock_cb)(hs_common_usb_lock_t *) = hs_usb_test_unlock_cb;
    usr = &g_usr;
    hs_common_usb_lock_callbacks_get(&lock, &lock_cb, &unlock_cb, &usr);
    HS_USB_TEST_CHECK(lock_cb == NULL && unlock_cb == NULL && usr == NULL);
    hs_usb_test_lock_init(&g_lock);
    hs_common_usb_lock_callbacks_set(&lock, hs_usb_test_lock_cb,
            hs_usb_test_unlock_cb, &g_lock);
    hs_common_usb_lock_callbacks_get(&lock, &lock_cb, &unlock_cb, &usr);
    HS_USB_TEST_CHECK(lock_cb == hs_usb_test_lock_cb &&
            unlock_cb == hs_usb_test_unlock_cb && usr == &g_lock);
    return true;
}

static bool test_setup(void)
{
    static hs_common_usb_setup_t setup;
    memset(&setup, 0x5a, sizeof(setup));
    hs_common_usb_setup_init(&setup);
    uint8_t request_type = 1, request = 1;
    uint16_t value = 1, index = 1, length = 1;
    hs_common_usb_setup_request_get(&setup, &request_type, &request);
    hs_common_usb_setup_params_get(&setup, &value, &index, &length);
    HS_USB_TEST_CHECK(request_type == 0 && request == 0);
    HS_USB_TEST_CHECK(value == 0 && index == 0 && length == 0);
    hs_common_usb_setup_request_set(&setup, 0x80, 0x06);
    hs_common_usb_setup_params_set(&setup, 0x0100, 0x0002, 0x0012);
    hs_common_usb_setup_request_get(&setup, &request_type, &request);
    hs_common_usb_setup_params_get(&setup, &value, &index, &length);
    HS_USB_TEST_CHECK(request_type == 0x80 && request == 0x06);
    HS_USB_TEST_CHECK(value == 0x0100 && index == 0x0002 && length == 0x0012);
    return true;
}

static bool test_device_ops(void)
{
    static hs_common_usb_device_ops_t ops;
    memset(&ops, 0x5a, sizeof(ops));
    hs_common_usb_device_ops_init(&ops);
    hs_common_usb_error_t (*desc_cb)(hs_common_usb_device_t *, uint8_t, uint8_t,
            const uint8_t **, size_t *) = NULL;
    hs_common_usb_error_t (*control_cb)(hs_common_usb_device_t *,
            const hs_common_usb_setup_t *, uint8_t *, size_t, size_t *) = NULL;
    hs_common_usb_error_t (*ep_in_cb)(hs_common_usb_device_t *, uint8_t,
            uint8_t *, size_t, size_t *) = NULL;
    hs_common_usb_error_t (*ep_out_cb)(hs_common_usb_device_t *, uint8_t,
            const uint8_t *, size_t, size_t *) = NULL;
    void (*reset_cb)(hs_common_usb_device_t *) = NULL;
    hs_common_usb_error_t (*loop_cb)(hs_common_usb_device_t *) = NULL;
    hs_common_usb_device_ops_control_get(&ops, &desc_cb, &control_cb);
    hs_common_usb_device_ops_endpoint_get(&ops, &ep_in_cb, &ep_out_cb);
    hs_common_usb_device_ops_lifecycle_get(&ops, &reset_cb, &loop_cb);
    HS_USB_TEST_CHECK(desc_cb == NULL && control_cb == NULL);
    HS_USB_TEST_CHECK(ep_in_cb == NULL && ep_out_cb == NULL);
    HS_USB_TEST_CHECK(reset_cb == NULL && loop_cb == NULL);

    hs_common_usb_device_ops_control_set(&ops, g_desc_cb, g_control_cb);
    hs_common_usb_device_ops_control_get(&ops, &desc_cb, &control_cb);
    HS_USB_TEST_CHECK(desc_cb == g_desc_cb && control_cb == g_control_cb);
    hs_common_usb_device_ops_endpoint_set(&ops, g_ep_in_cb, g_ep_out_cb);
    hs_common_usb_device_ops_endpoint_get(&ops, &ep_in_cb, &ep_out_cb);
    HS_USB_TEST_CHECK(ep_in_cb == g_ep_in_cb && ep_out_cb == g_ep_out_cb);
    hs_common_usb_device_ops_lifecycle_set(&ops, g_reset_cb, g_loop_cb);
    hs_common_usb_device_ops_lifecycle_get(&ops, &reset_cb, &loop_cb);
    HS_USB_TEST_CHECK(reset_cb == g_reset_cb && loop_cb == g_loop_cb);
    return true;
}

static bool run(void)
{
    return test_guest_mem_and_lock() && test_setup() && test_device_ops();
}

int main(void)
{
    return run() ? 0 : 1;
}
