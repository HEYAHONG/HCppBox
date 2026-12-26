#include "hs_virtio_i2c_test_common.h"

static hs_common_virtio_i2c_t g_dev;
static hs_vt_env_t g_env;
static hs_i2c_test_mock_t g_mock;
static hs_common_virtio_i2c_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_i2c_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(host != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host,
            HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_RESET));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ACCESS_PLATFORM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_driver_features_write(&g_dev.base, 0,
            HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST));
    (void)guest;
    hs_common_virtio_i2c_deinit(&g_dev);

    /* v1 legacy：未协商 bit0 拒绝驱动，后提交不清 broken，需 reset 恢复 */
    HS_VIRTIO_TEST_CHECK(hs_i2c_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    hs_vt_legacy_guest_features(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 0, 4, 1, 0, 4096) != NULL);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_vt_legacy_guest_features(&g_dev.base, 1u << HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_common_virtio_device_reset(&g_dev.base);
    hs_vt_legacy_guest_features(&g_dev.base, 1u << HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 0, 4, 1, 0, 4096) != NULL);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
    hs_common_virtio_i2c_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
