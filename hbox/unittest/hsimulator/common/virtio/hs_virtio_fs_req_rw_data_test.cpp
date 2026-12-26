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
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    /* 正常 FUSE_READ 后端写 dataout */
    g_mock.sync_error = 0;
    g_mock.sync_payload_len = 10;
    memcpy(g_mock.sync_payload, "0123456789", 10);
    g_mock.sync_write_payload = 1;
    g_mock.sync_no_reply = 0;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_READ, 0x101, 48);
    memcpy(g_env.mem.buf + 0x30000 + 40, "read-in!", 8);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 48, 0x10000, 16 + 16);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 26 && err == 0 && unique == 0x101);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10000 + 16, "0123456789", 10) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.datain_len == 8);
    /* FUSE_WRITE 逐字节 helper 边界：使用 pending 槽读取 datain/写 payload */
    g_mock.sync_write_payload = 0; g_mock.sync_payload_len = 0;
    g_mock.submit_mode = 1;
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_WRITE, 0x102, 56);
    memcpy(g_env.mem.buf + 0x30400 + 40, "write-in-data-16", 16);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30400, 56, 0x10400, 16 + 8);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t datain[16];
    uint8_t whole[56];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read(&g_dev, token, 0, whole, 56));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read_datain(&g_dev, token, 0, datain, 16));
    HS_VIRTIO_TEST_CHECK(memcmp(datain, "write-in-data-16", 16) == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read_datain(&g_dev, token, 10, datain, 8));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_write_payload(&g_dev, token, 0, "ABCDEFGH", 8));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_write_payload(&g_dev, token, 0, "ABCDEFGHI", 9));
    hs_common_virtio_fs_req_complete_locked(&g_dev, token, ctx, 0, 8, false);
    hs_vt_loop(&g_dev.base);
    hs_fs_parse_out(&g_env.mem, 0x10400, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 24 && err == 0 && unique == 0x102);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10400 + 16, "ABCDEFGH", 8) == 0);
    g_mock.submit_mode = 0;
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
