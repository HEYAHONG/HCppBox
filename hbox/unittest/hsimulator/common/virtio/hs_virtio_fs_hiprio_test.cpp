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
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    g_mock.history_count = 0;
    /* 非法 hiprio opcode -> -EINVAL 不转发后端 */
    uint32_t subs = g_mock.submit_calls;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_READ, 0x10, 40);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30000, 40, 0x10000, 16);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == -22 && unique == 0x10);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == subs);
    /* legal FORGET payload 8B 无回复 */
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_FORGET, 0x11, 48);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30400, 48, 0x10400, 16);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == subs + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.from_hiprio == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.datain_len == 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 0);
    /* INTERRUPT / BATCH_FORGET 合法 */
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_INTERRUPT, 0x12, 48);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30800, 48, 0x10800, 16);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == subs + 2);
    hs_fs_build_header(&g_env.mem, 0x30c00, 0, HS_COMMON_VIRTIO_FS_FUSE_BATCH_FORGET, 0x13, 48);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30c00, 48, 0x10c00, 16);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == subs + 3);
    /* 每次 loop 先处理 hiprio 再普通请求 */
    g_mock.sync_error = 0; g_mock.sync_no_reply = 0;
    hs_fs_build_header(&g_env.mem, 0x31000, 0, HS_COMMON_VIRTIO_FS_FUSE_FORGET, 0x20, 48);
    hs_fs_build_header(&g_env.mem, 0x31400, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x21, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x31400, 40, 0x11400, 16);
    hs_fs_publish_next(&g_env.mem, 0, 0x31000, 48, 0x11000, 16);
    g_mock.history_count = 0;
    /* 触发 loop 背压消费：发布在 avail 前未通知 */
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.history_count >= 2);
    HS_VIRTIO_TEST_CHECK(g_mock.history_opcode[0] == HS_COMMON_VIRTIO_FS_FUSE_FORGET);
    HS_VIRTIO_TEST_CHECK(g_mock.history_opcode[1] == HS_COMMON_VIRTIO_FS_FUSE_GETATTR);
    /* hiprio 槽满不阻塞普通队列：填满 hiprio 槽后普通请求仍可处理 */
    g_mock.submit_mode = 1;
    g_mock.pending_token_valid = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS; i++)
    {
        uint64_t a = 0x10000u + i * 0x100u;
        hs_fs_build_header(&g_env.mem, a, 0, HS_COMMON_VIRTIO_FS_FUSE_INTERRUPT, 100 + i, 48);
        hs_fs_publish_next(&g_env.mem, 0, a, 48, 0x18000 + i * 0x40, 16);
    }
    /* 重新配置 hiprio 队列 ring 以避免 used ring 超过简单范围，只测试槽满消费 */
    hs_vt_notify(&g_dev.base, 0);
    g_mock.submit_mode = 0;
    hs_fs_build_header(&g_env.mem, 0x31500, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x33, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x31500, 40, 0x11800, 16);
    uint32_t subs2 = g_mock.submit_calls;
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == subs2 + 1);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
