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
    /* 会话未建立非 INIT used0 */
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 1, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 40, 0x10000, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 0);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    /* 可读<40 used0 */
    uint64_t before = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 20, 0x10000, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, before) == 0);
    /* in.len != readable -> -EINVAL used16 */
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x77, 100);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30400, 40, 0x10400, 16);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10400, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == -22 && unique == 0x77);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, before + 1) == 16);
    /* 可写 1..15 -> used0 */
    before = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 2, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30800, 40, 0x10800, 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, before) == 0);
    /* 后端 ERROR -> -EIO used16 */
    g_mock.submit_mode = 2;
    hs_fs_build_header(&g_env.mem, 0x30c00, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 3, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30c00, 40, 0x10c00, 16);
    hs_fs_parse_out(&g_env.mem, 0x10c00, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == -5);
    /* 未知 opcode 透传 -ENOSYS */
    g_mock.submit_mode = 0; g_mock.sync_error = -38;
    g_mock.sync_write_payload = 0; g_mock.sync_payload_len = 0;
    hs_fs_build_header(&g_env.mem, 0x31000, 0, 200, 4, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x31000, 40, 0x11000, 16);
    hs_fs_parse_out(&g_env.mem, 0x11000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == -38);
    /* payload_len 超容量 -> -EIO used16 不越界 */
    g_mock.sync_error = 0;
    g_mock.sync_payload_len = 20;
    g_mock.sync_write_payload = 1;
    hs_fs_build_header(&g_env.mem, 0x31400, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 5, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x31400, 40, 0x11400, 16 + 4);
    hs_fs_parse_out(&g_env.mem, 0x11400, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == -5);
    /* 异步 PENDING + complete_locked + loop 写回 */
    g_mock.sync_write_payload = 0; g_mock.sync_payload_len = 0;
    g_mock.submit_mode = 1;
    hs_fs_build_header(&g_env.mem, 0x31800, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 6, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x31800, 40, 0x11800, 16 + 5);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0);
    size_t n = strlen("async");
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_write_payload(&g_dev, token, 0, "async", (uint32_t)n));
    hs_common_virtio_fs_req_complete_locked(&g_dev, token, ctx, 0, (uint32_t)n, false);
    hs_vt_loop(&g_dev.base);
    hs_fs_parse_out(&g_env.mem, 0x11800, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 + (uint32_t)n && err == 0 && unique == 6);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x11800 + 16, "async", n) == 0);
    g_mock.submit_mode = 0;
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
