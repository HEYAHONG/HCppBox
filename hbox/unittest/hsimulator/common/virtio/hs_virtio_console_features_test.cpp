#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool check_common(const hs_common_virtio_features_t *f)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_RING_EVENT_IDX));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_IN_ORDER));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_RING_RESET));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_ACCESS_PLATFORM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_SR_IOV));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    return true;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0x7, 2, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(check_common(h));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_CONSOLE_F_SIZE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, 3));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    hs_common_virtio_features_t guest = hs_vt_features({HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[3].role == HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_TX);
    hs_common_virtio_console_deinit(&g_dev);
    /* legacy 特性过滤 */
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0x7, 2, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_CONSOLE_F_SIZE));
    hs_common_virtio_console_deinit(&g_dev);
    /* init 校验 */
    hs_console_test_backend_prepare(&g_mock, &g_backend, 1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE, 1, 80, 24);
    g_backend.params.cols_rows_valid = 0;
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 2, 80, 24);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdefX", 65);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 17, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0x8, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
