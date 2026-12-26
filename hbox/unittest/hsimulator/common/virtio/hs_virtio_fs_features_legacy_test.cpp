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
    hs_fs_default_config(&cfg, 1, true, 64);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, &cfg) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_FS_F_NOTIFICATION));
    /* 未提交映射 N+1；legacy commit notification 后 q1=notify q2=req */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    hs_vt_legacy_guest_features(&g_dev.base,
            (1u << HS_COMMON_VIRTIO_FS_F_NOTIFICATION));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_NOTIFICATION);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 2) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    /* v1 配置 legacy_native 可读，FUSE 会话端序由 INIT 探测独立 */
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 36, b, 4, true) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, true) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 8) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_session_is_init == 1 &&
            g_mock.last_session_big_endian == 1);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x35000, 1, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == 0 && unique == 0x1111);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
