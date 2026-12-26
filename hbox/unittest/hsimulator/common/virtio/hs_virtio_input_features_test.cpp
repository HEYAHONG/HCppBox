#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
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
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(check_common(h));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    /* 全部 sel 设备特定位 0（bits0..23 与部分保留位） */
    for(uint32_t i = 0; i < 24u; i++)
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, i));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, 24));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, 25));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, 42));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, 50));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.get_features(&g_dev, &g_dev.base, NULL) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_feature_set(&guest, 1);
    hs_common_virtio_feature_set(&guest, 50);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[0].role == HS_COMMON_VIRTIO_INPUT_ROLE_EVENT);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[1].role == HS_COMMON_VIRTIO_INPUT_ROLE_STATUS);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[2].role == 0);
    /* 无可见配置变化（UNSET/0） */
    uint8_t img[136];
    for(uint32_t off = 0; off < 136u; off += 4u)
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                img + off, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(img[0] == 0 && img[1] == 0 && img[2] == 0);
    hs_common_virtio_input_deinit(&g_dev);
    /* modern-only：v1 core 拒绝 */
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    return true;
}
int main(void){ return run()?0:1; }
