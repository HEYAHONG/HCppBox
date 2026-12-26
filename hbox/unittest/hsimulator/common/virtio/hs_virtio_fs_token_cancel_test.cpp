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
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 3, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    g_mock.submit_mode = 1;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x10, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 40, 0x10000, 8);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    /* queue_reset 取消该队列 token */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    uint32_t used = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_common_virtio_fs_req_complete(&g_dev, token, ctx, 0, 0, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used);
    uint8_t zero_buf[4] = {0};
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read(&g_dev, token, 0, zero_buf, 4));
    /* 其他队列不受影响；槽复用新 token 与旧 token 隔离 */
    g_mock.pending_token_valid = 0;
    hs_fs_test_reset_pub(2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x11, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30400, 40, 0x10400, 16);
    uint64_t token2 = g_mock.pending_token;
    HS_VIRTIO_TEST_CHECK(token2 != token && token2 != 0);
    hs_common_virtio_fs_req_complete(&g_dev, token, g_mock.pending_ctx, 0, 0, false);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 1);
    /* reset 取消全部队列 */
    g_mock.submit_mode = 1;
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x12, 40);
    hs_fs_submit(&g_dev, &g_env, 3, 0x30800, 40, 0x10800, 16);
    uint32_t cancels = g_mock.cancel_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 2);
    /* poll 完成路径 */
    g_mock.submit_mode = 0;
    HS_VIRTIO_TEST_CHECK(hs_fs_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_fs_test_reset_pub_all();
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    g_mock.submit_mode = 1;
    g_mock.pending_token_valid = 0;
    g_mock.poll_ready = 0;
    g_mock.pending_error = 0;
    g_mock.pending_payload_len = 0;
    g_mock.pending_no_reply = 0;
    hs_fs_build_header(&g_env.mem, 0x30c00, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x13, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30c00, 40, 0x10c00, 16);
    uint64_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
    g_mock.poll_ready = 1;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) >= used_before + 1);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
