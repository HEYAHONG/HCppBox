#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS,
             HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS,
             HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL,
             HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER, HS_COMMON_VIRTIO_NET_F_STANDBY});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    uint32_t w1 = hs_common_virtio_device_host_features_read(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK((w1 & (1u << (HS_COMMON_VIRTIO_NET_F_RSS - 32u))) != 0);
    HS_VIRTIO_TEST_CHECK((w1 & (1u << (HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX - 32u))) != 0);
    uint32_t w2 = hs_common_virtio_device_host_features_read(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK((w2 & (1u << (HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT - 64u))) != 0);
    HS_VIRTIO_TEST_CHECK((w2 & (1u << (HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER - 64u))) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 4) == 0);
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_RESET));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_common_virtio_net_deinit(&g_dev);

    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS,
             HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_RSS));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
