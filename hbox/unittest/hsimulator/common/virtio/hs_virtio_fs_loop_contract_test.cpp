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
    g_mock.sync_error = 0; g_mock.sync_no_reply = 0;
    g_mock.sync_write_payload = 0; g_mock.sync_payload_len = 0;
    /* 活跃 loop 先 hiprio 再请求队列背压 */
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x401, 40);
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_FORGET, 0x402, 48);
    hs_fs_publish_next(&g_env.mem, 2, 0x30000, 40, 0x10000, 16);
    hs_fs_publish_next(&g_env.mem, 0, 0x30400, 48, 0x10400, 16);
    g_mock.history_count = 0;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.history_count >= 2);
    HS_VIRTIO_TEST_CHECK(g_mock.history_opcode[0] == HS_COMMON_VIRTIO_FS_FUSE_FORGET);
    HS_VIRTIO_TEST_CHECK(g_mock.history_opcode[1] == HS_COMMON_VIRTIO_FS_FUSE_GETATTR);
    /* suspend_pending 仅 drain 已完成槽，不 pop/不 notify_poll/不投递通知 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x403, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x30800, 40, 0x10800, 16);
    hs_vt_notify(&g_dev.base, 2);
    uint32_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
    /* 新的 avail 与通知消息在 drain 阶段不得处理 */
    hs_fs_build_header(&g_env.mem, 0x30c00, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x404, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x30c00, 40, 0x10c00, 16);
    uint8_t payload[16] = {0};
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x11000, 64);
    hs_common_virtio_fs_notify_pending(&g_dev);
    g_dev.base.flags.suspend_pending = 1;
    /* drain 完成已 PENDING 的 token？此处未 complete 故不写 used */
    uint32_t polls = g_mock.notify_poll_calls;
    g_mock.poll_ready = 1;
    g_mock.pending_error = 0; g_mock.pending_payload_len = 0; g_mock.pending_no_reply = 0;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_before + 1);
    /* drain 阶段不允许 pop */
    g_dev.flags.notify_pending = 1;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == polls);
    /* 恢复后活跃 loop 应用通知待发/背压缓冲 */
    g_dev.base.flags.suspend_pending = 0;
    g_dev.base.flags.suspended = 0;
    g_dev.base.status |= HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls > polls);
    g_mock.submit_mode = 0;
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
