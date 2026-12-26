#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CSUM,
             HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_HOST_TSO6,
             HS_COMMON_VIRTIO_NET_F_HOST_UFO, HS_COMMON_VIRTIO_NET_F_HOST_ECN,
             HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4,
             HS_COMMON_VIRTIO_NET_F_GUEST_TSO6, HS_COMMON_VIRTIO_NET_F_GUEST_UFO,
             HS_COMMON_VIRTIO_NET_F_GUEST_ECN, HS_COMMON_VIRTIO_NET_F_RSS,
             HS_COMMON_VIRTIO_NET_F_HASH_REPORT, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL,
             HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT, HS_COMMON_VIRTIO_NET_F_RSC_EXT,
             HS_COMMON_VIRTIO_NET_F_MQ});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_HOST_TSO4});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_HOST_ECN});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_HOST_ECN});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_GUEST_TSO4});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_CTRL_RX});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA, HS_COMMON_VIRTIO_NET_F_HASH_REPORT});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    guest = hs_vt_features({HS_COMMON_VIRTIO_NET_F_RSC_EXT});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    /* FEATURES_OK 写入失败时状态保持 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t bad = hs_vt_features({HS_COMMON_VIRTIO_NET_F_HOST_ECN});
    hs_common_virtio_feature_set(&bad, HS_COMMON_VIRTIO_F_VERSION_1);
    for(uint32_t i = 0; i < 4; i++)
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g_dev.base, i, bad.word[i]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
