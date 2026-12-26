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
    /* INIT 可写<16：不更新会话、不调 session_reset/submit */
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_INIT, 0x1, 40 + 64);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 40 + 64, 0x10000, 8);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.session_reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 0);
    /* INIT 可写>=16 建立会话并透传 payload；后端写 fuse_init_out 示例 64B */
    uint8_t init_payload[64];
    for(uint32_t i = 0; i < 64; i++) init_payload[i] = (uint8_t)(i + 1);
    memcpy(g_env.mem.buf + 0x30400 + 40, init_payload, 64);
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_INIT, 0x2, 40 + 64);
    g_mock.sync_error = 0;
    g_mock.sync_payload_len = 64;
    for(uint32_t i = 0; i < 64; i++) g_mock.sync_payload[i] = (uint8_t)(0x80 + i);
    g_mock.sync_write_payload = 1;
    g_mock.sync_no_reply = 0;
    hs_fs_submit(&g_dev, &g_env, 2, 0x30400, 40 + 64, 0x10400, 16 + 64);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.session_reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.is_init == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.datain_len == 64);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10400, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 80 && err == 0 && unique == 2);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10400 + 16, g_mock.sync_payload, 64) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 1) == 80);
    /* 新 INIT 切换端序并通知后端；后续通知 payload 按新端序 */
    hs_fs_build_header(&g_env.mem, 0x31000, 1, HS_COMMON_VIRTIO_FS_FUSE_INIT, 0x3, 40);
    g_mock.sync_payload_len = 0; g_mock.sync_write_payload = 0;
    hs_fs_submit(&g_dev, &g_env, 2, 0x31000, 40, 0x11000, 16);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_big_endian == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_session_is_init == 1 &&
            g_mock.last_session_big_endian == 1);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
