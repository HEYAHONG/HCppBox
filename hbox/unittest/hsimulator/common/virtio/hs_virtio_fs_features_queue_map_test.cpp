#include "hs_virtio_fs_test_common.h"

static hs_common_virtio_fs_t g_dev;
static hs_vt_env_t g_env;
static hs_fs_test_mock_t g_mock;
static hs_common_virtio_fs_backend_t g_backend;

static bool setup_default(void)
{
    if(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_fs_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return true;
}

static bool run(void)
{
    hs_common_virtio_fs_backend_config_t cfg;
    hs_fs_default_config(&cfg, 2, false, 0);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_count_max == 3);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_FS_F_NOTIFICATION));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    /* 未协商映射 q0 hp,q1/q2 req */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) ==
            HS_COMMON_VIRTIO_FS_ROLE_HIPRIO);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 2) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_fs_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_fs_deinit(&g_dev);
    /* 支持通知 N=2 -> q0 hp,q1 notify,q2/q3 req */
    hs_fs_default_config(&cfg, 2, true, 64);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_count_max == 4);
    hf = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_FS_F_NOTIFICATION));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) ==
            HS_COMMON_VIRTIO_FS_ROLE_HIPRIO);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 3) == 0);
    /* 协商 FEATURES_OK 前不含 notification? 先协商拒绝通知的子集 */
    hs_common_virtio_features_t guest = hs_vt_features({});
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 3) == 0);
    hs_common_virtio_fs_deinit(&g_dev);
    /* features_commit NULL 等价空操作，协商后映射切换 */
    hs_fs_default_config(&cfg, 2, true, 64);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_fs_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_NOTIFICATION);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 2) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
