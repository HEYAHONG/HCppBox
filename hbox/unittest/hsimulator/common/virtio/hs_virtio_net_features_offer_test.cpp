#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, 0, 1,
            {HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
             HS_COMMON_VIRTIO_NET_F_HOST_ECN, HS_COMMON_VIRTIO_NET_F_HASH_REPORT,
             HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS,
             HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL,
             HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_CSUM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_HOST_TSO4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_HOST_ECN));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_HASH_REPORT));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_RSS));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT));
    hs_common_virtio_net_deinit(&g_dev);

    /* 全 caps + CTRL_VQ 但缺 tunnel 依赖时清理 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CSUM,
             HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_HOST_ECN,
             HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL,
             HS_COMMON_VIRTIO_NET_F_HASH_REPORT, HS_COMMON_VIRTIO_NET_F_IPSEC,
             HS_COMMON_VIRTIO_NET_F_GSO, HS_COMMON_VIRTIO_NET_F_STANDBY});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_CTRL_VQ));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_HOST_ECN));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_RSS));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_HASH_REPORT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_IPSEC));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_GSO));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_STANDBY));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_SR_IOV));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
