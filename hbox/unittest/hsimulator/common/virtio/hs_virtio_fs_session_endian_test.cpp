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
    /* 小端 INIT 探测 */
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_big_endian == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.session_reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_session_is_init == 1 &&
            g_mock.last_session_big_endian == 0);
    /* 旧在途请求按旧端序响应；新 INIT 切换大端 */
    g_mock.submit_mode = 1;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x22, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x30000, 40, 0x10000, 16);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t old_token = g_mock.pending_token;
    void *old_ctx = g_mock.pending_ctx;
    g_mock.submit_mode = 0;
    hs_fs_build_header(&g_env.mem, 0x30400, 1, HS_COMMON_VIRTIO_FS_FUSE_INIT, 0x33, 40);
    hs_fs_publish_next(&g_env.mem, 3, 0x30400, 40, 0x10400, 16);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_big_endian == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_session_is_init == 1 &&
            g_mock.last_session_big_endian == 1);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10400, 1, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == 0 && unique == 0x33);
    /* 完成旧请求 -> 响应仍按旧小端 */
    g_mock.poll_ready = 1;
    g_mock.pending_error = 0;
    g_mock.pending_payload_len = 0;
    g_mock.pending_no_reply = 0;
    g_mock.pending_token_valid = 1;
    g_mock.pending_token = old_token;
    g_mock.pending_ctx = old_ctx;
    (void)hs_vt_loop(&g_dev.base);
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == 0 && unique == 0x22);
    /* 大端会话请求头按大端解析 */
    g_mock.submit_mode = 0; g_mock.sync_write_payload = 0;
    hs_fs_build_header(&g_env.mem, 0x30800, 1, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x44, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x30800, 40, 0x10800, 16);
    hs_vt_notify(&g_dev.base, 2);
    hs_fs_parse_out(&g_env.mem, 0x10800, 1, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 16 && err == 0 && unique == 0x44);
    /* 会话无效首个非 INIT -> used0 不写 */
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_fs_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_fs_test_reset_pub_all();
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    uint8_t saved[16]; memcpy(saved, g_env.mem.buf + 0x10c00, 16);
    hs_fs_build_header(&g_env.mem, 0x30c00, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x55, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x30c00, 40, 0x10c00, 16);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(memcmp(saved, g_env.mem.buf + 0x10c00, 16) == 0);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
