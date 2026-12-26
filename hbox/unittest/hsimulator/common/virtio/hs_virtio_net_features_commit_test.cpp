#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_MQ,
             HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM,
             HS_COMMON_VIRTIO_NET_F_GUEST_TSO4, HS_COMMON_VIRTIO_NET_F_GUEST_ECN});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit != NULL);
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_MQ, HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS,
            HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4,
            HS_COMMON_VIRTIO_NET_F_GUEST_ECN}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_offloads == ((1ULL << 1) | (1ULL << 7) | (1ULL << 9)));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) == HS_COMMON_VIRTIO_NET_ROLE_RX);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 3) == HS_COMMON_VIRTIO_NET_ROLE_TX);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_size_max_get(&g_dev, &g_dev.base, 4) == HS_COMMON_VIRTIO_NET_CTRL_QUEUE_SIZE);
    /* 未协商前默认队列映射 */
    hs_common_virtio_net_deinit(&g_dev);
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_MQ});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[2].role == 0);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_MQ}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[4].role == HS_COMMON_VIRTIO_NET_ROLE_CTRL);
    /* legacy 提交路径 */
    hs_common_virtio_net_deinit(&g_dev);
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS,
             HS_COMMON_VIRTIO_NET_F_GUEST_CSUM});
    hs_vt_env_init(&g_env);
    hs_common_virtio_net_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_init(&g_dev, &g_backend, &rt) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, (1u<<HS_COMMON_VIRTIO_NET_F_CTRL_VQ)|
            (1u<<HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS)|
            (1u<<HS_COMMON_VIRTIO_NET_F_GUEST_CSUM));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_offloads == (1ULL << 1));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
