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
    HS_VIRTIO_TEST_CHECK(g_dev.ops.get_shm_region == NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.shm_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    /* SETUPMAPPING/REMOVEMAPPING 透传后端错误 */
    g_mock.sync_error = -95; g_mock.sync_write_payload = 0;
    g_mock.sync_payload_len = 0; g_mock.sync_no_reply = 0;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_SETUPMAPPING, 0x1, 80);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 80, 0x10000, 16);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(err == -95);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.opcode == HS_COMMON_VIRTIO_FS_FUSE_SETUPMAPPING);
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_REMOVEMAPPING, 0x2, 48);
    g_mock.sync_error = -38;
    hs_fs_submit(&g_dev, &g_env, 2, 0x30400, 48, 0x10400, 16);
    hs_fs_parse_out(&g_env.mem, 0x10400, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(err == -38);
    /* 无 DAX 仍支持 READ/WRITE */
    g_mock.sync_error = 0; g_mock.sync_payload_len = 4;
    memcpy(g_mock.sync_payload, "DATA", 4);
    g_mock.sync_write_payload = 1;
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_READ, 0x3, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30800, 40, 0x10800, 16 + 4);
    hs_fs_parse_out(&g_env.mem, 0x10800, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 20 && err == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10800 + 16, "DATA", 4) == 0);
    hs_fs_build_header(&g_env.mem, 0x30c00, 0, HS_COMMON_VIRTIO_FS_FUSE_WRITE, 0x4, 48);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30c00, 48, 0x10c00, 16 + 4);
    hs_fs_parse_out(&g_env.mem, 0x10c00, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 20 && err == 0);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
