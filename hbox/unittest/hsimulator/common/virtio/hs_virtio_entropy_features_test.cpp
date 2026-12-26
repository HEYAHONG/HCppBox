#include "hs_virtio_entropy_test_common.h"

static hs_common_virtio_entropy_t g_dev;
static hs_vt_env_t g_env;
static hs_entropy_test_mock_t g_mock;
static hs_common_virtio_entropy_backend_t g_backend;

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
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_ORDER_PLATFORM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_SR_IOV));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_entropy_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(host != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(check_common(host));
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_OK);
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    hs_common_virtio_entropy_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_entropy_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(host != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_EVENT_IDX));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_RESET));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_common_virtio_entropy_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
