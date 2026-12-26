#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, true, true, true) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(host != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_CAN_FD));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ACCESS_PLATFORM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);

    hs_common_virtio_features_t f = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &f) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    f = hs_vt_features({ HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES });
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &f) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    f = hs_vt_features({ HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC });
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &f) == 0);
    f = hs_vt_features({ HS_COMMON_VIRTIO_CAN_F_CAN_FD });
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &f) == 0);
    f = hs_vt_features({ HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC,
            HS_COMMON_VIRTIO_CAN_F_CAN_FD, HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES,
            HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK });
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &f) == 0);
    /* 现代非法组合 FEATURES_OK 被拒 */
    hs_common_virtio_features_t bad = hs_vt_features({ HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &bad) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == 0);
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_host(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 0) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 2) == 16);
    hs_common_virtio_can_deinit(&g_dev);

    /* 能力映射：无 classic 时 RTR 不提供 */
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            false, true, false, true) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_CAN_FD));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK));
    hs_common_virtio_can_deinit(&g_dev);

    /* legacy 非法组合拒绝，提交不清 broken，需要 reset 后合法协商 */
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            true, true, false, false) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_vt_legacy_guest_features(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 0, 4, 1, 0, 4096) != NULL);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_vt_legacy_guest_features(&g_dev.base,
            1u << HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_common_virtio_device_reset(&g_dev.base);
    hs_vt_legacy_guest_features(&g_dev.base,
            1u << HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 0, 4, 1, 0, 4096) != NULL);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
