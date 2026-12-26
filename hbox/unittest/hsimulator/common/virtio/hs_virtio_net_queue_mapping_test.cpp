#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 16,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_MQ,
             HS_COMMON_VIRTIO_NET_F_RSS});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_count_max == 33);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queue_count_max <= HS_COMMON_VIRTIO_QUEUE_MAX);
    /* 未协商 MQ/RSS/CTRL_VQ：仅 q0/q1 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 2) == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 2) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 3) == 0);
    hs_common_virtio_net_deinit(&g_dev);

    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 16,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_MQ});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_MQ}) == HS_COMMON_VIRTIO_OK);
    for(uint32_t i = 0; i < 32; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, i) == ((i & 1u) ? 2u : 1u));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, i) == 8);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 32) == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 32) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 33) == 0);
    hs_common_virtio_net_deinit(&g_dev);

    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 16,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_RSS}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 31) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 32) == 3);
    hs_common_virtio_net_deinit(&g_dev);

    /* legacy v1 动态映射 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_MQ});
    hs_vt_env_init(&g_env);
    hs_common_virtio_net_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_init(&g_dev, &g_backend, &rt) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, (1u<<HS_COMMON_VIRTIO_NET_F_CTRL_VQ)|
            (1u<<HS_COMMON_VIRTIO_NET_F_MQ));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 3) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 4) == 3);
    hs_common_virtio_net_deinit(&g_dev);

    /* init 拒绝非法 pairs 参数 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 17,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
