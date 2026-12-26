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
    /* FORGET 即使给可写缓冲/后端带 payload 仍 used0 */
    g_mock.sync_payload_len = 5;
    memcpy(g_mock.sync_payload, "abcde", 5);
    g_mock.sync_write_payload = 1;
    g_mock.sync_no_reply = 0;
    uint32_t subs = g_mock.submit_calls;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_FORGET, 0x1, 48);
    uint64_t before = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30000, 48, 0x10000, 64);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == subs + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, before) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == 0);
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_BATCH_FORGET, 0x2, 48);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30400, 48, 0x10400, 32);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, before + 1) == 0);
    /* INTERRUPT 后端 no_reply -> used0 */
    g_mock.sync_no_reply = 1;
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_INTERRUPT, 0x3, 48);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30800, 48, 0x10800, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, before + 2) == 0);
    /* INTERRUPT 有回复 */
    g_mock.sync_no_reply = 0; g_mock.sync_payload_len = 0;
    g_mock.sync_write_payload = 0; g_mock.sync_error = 0;
    hs_fs_build_header(&g_env.mem, 0x30c00, 0, HS_COMMON_VIRTIO_FS_FUSE_INTERRUPT, 0x4, 48);
    hs_fs_submit(&g_dev, &g_env, 0, 0x30c00, 48, 0x10c00, 16);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10c00, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == 0 && unique == 0x4);
    /* 普通请求可写 1..15 字节 -> used0 不写越界 */
    hs_fs_build_header(&g_env.mem, 0x31000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x5, 40);
    uint64_t before2 = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_fs_submit(&g_dev, &g_env, 2, 0x31000, 40, 0x11000, 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, before2) == 0);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
