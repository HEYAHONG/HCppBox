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
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 16) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 16) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    /* 挂起 pending 请求与通知待发 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x1, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 40, 0x10000, 16);
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_INTERRUPT, 0x2, 48);
    g_mock.submit_mode = 1;
    hs_fs_submit(&g_dev, &g_env, 0, 0x30400, 48, 0x10400, 16);
    uint8_t payload[16]; memset(payload, 0x44, sizeof(payload));
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    hs_common_virtio_fs_notify_pending(&g_dev);
    uint64_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t cancels = g_mock.cancel_calls;
    uint32_t resets = g_mock.reset_calls;
    uint32_t sess = g_mock.session_reset_calls;
    uint8_t tag_before[4]; memcpy(tag_before, g_env.mem.buf, 0);
    (void)tag_before;
    uint32_t tag[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0,
            (uint8_t *)tag, 4, false) == HS_COMMON_VIRTIO_OK);
    uint32_t u = hs_vt_q_used_idx(&g_env.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 2);
    HS_VIRTIO_TEST_CHECK(g_mock.session_reset_calls == sess + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_session_is_init == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.notify_pending == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == u);
    uint32_t tag_after[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0,
            (uint8_t *)tag_after, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(memcmp(tag, tag_after, 4) == 0);
    /* reset 后角色回未协商映射 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    /* queue_reset 只清对应队列、不清会话/后端待发通知 */
    HS_VIRTIO_TEST_CHECK(hs_fs_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_fs_test_reset_pub_all();
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 16) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 16) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x3, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30800, 40, 0x10800, 16);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 1);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
