#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(host != NULL);
    for(uint32_t b = 0; b <= 5; b++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, b));
    }
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, 6));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ACCESS_PLATFORM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 0) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 4) == 0);
    /* 未协商条件队列不可用 */
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 4) == 0);
    /* 协商后条件队列可用 */
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ,
              HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 2) == 64);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 3) == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 4) == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 4) == 64);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* MUST_TELL_HOST require=1 时 modern 未接受 bit0 -> BAD_FEATURES */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u, true, false) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == 0);
    guest = hs_vt_features({ HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST });
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* require=0 未接受 bit0 接受；legacy 未接受 bit0 不失败 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u, false, false) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t empty_guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &empty_guest) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_balloon_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host,
            HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_vt_legacy_guest_features(&g_dev.base, 1u << HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 3);
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
