#include "hs_virtio_gpio_test_common.h"

static hs_common_virtio_gpio_t g_dev;
static hs_vt_env_t g_env;
static hs_gpio_test_mock_t g_mock;
static hs_common_virtio_gpio_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, NULL, 0, false) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_GPIO_F_IRQ));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ACCESS_PLATFORM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    hs_gpio_make_req(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE,
            0, HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING, 0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    hs_common_virtio_gpio_deinit(&g_dev);

    /* irq_supported=1 提供 bit0，未协商 eventq 不可用，协商后可用 */
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, NULL, 0, true) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_GPIO_F_IRQ));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_GPIO_F_IRQ }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) == 1);
    hs_common_virtio_gpio_deinit(&g_dev);

    /* v1 特性过滤/强制 27/30 */
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            2, NULL, 0, true) == HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_GPIO_F_IRQ));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_vt_legacy_guest_features(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 1) == 0);
    hs_vt_legacy_guest_features(&g_dev.base, 1u << HS_COMMON_VIRTIO_GPIO_F_IRQ);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 2);
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 0);
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
