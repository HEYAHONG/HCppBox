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
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_WRITE, 0x201, 48);
    memcpy(g_env.mem.buf + 0x30000 + 40, "01234567", 8);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 48, 0x10000, 16 + 8);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t buf[8];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read(&g_dev, token, 4, buf, 4));
    HS_VIRTIO_TEST_CHECK(memcmp(buf, &"\x10\0\0\0"[0], 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read_datain(&g_dev, token, 0, buf, 8));
    HS_VIRTIO_TEST_CHECK(memcmp(buf, "01234567", 8) == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read_datain(&g_dev, token, 1, buf, 8));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_write_payload(&g_dev, token, 0, "ABCDEFGH", 8));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_write_payload(&g_dev, token, 0, "ABCDEFGHI", 9));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_write_payload(&g_dev, token, 8, "x", 1));
    /* 会话端序快照不随新 INIT 变化：pending 槽仍按 LE，新 INIT BE 不改变其响应端序 */
    hs_common_virtio_fs_req_complete_locked(&g_dev, token, ctx, 0, 8, false);
    hs_vt_loop(&g_dev.base);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 24 && unique == 0x201);
    /* 已完成/复位后 helper 返回 false */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read(&g_dev, token, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_write_payload(&g_dev, token, 0, buf, 1));
    /* 多段链读取与越界失败 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x32000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x202, 56);
    uint64_t desc = hs_vt_q_base(2, 0);
    uint32_t slot = hs_fs_test_slot_seq[2] % 8u;
    uint32_t d = slot * 2u;
    hs_fs_test_slot_seq[2]++; hs_fs_test_avail_idx[2]++;
    hs_vt_split_desc(&g_env.mem, desc, d, 0x32000, 28, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0x32000 + 28, 28, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0x33000, 16, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, slot, (uint16_t)d, hs_fs_test_avail_idx[2]);
    hs_vt_notify(&g_dev.base, 2);
    token = g_mock.pending_token; ctx = g_mock.pending_ctx;
    uint8_t hdr[40];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read(&g_dev, token, 0, hdr, 40));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read(&g_dev, token, 40, hdr, 16));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read(&g_dev, token, 40, hdr, 17));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read(&g_dev, token, 56, hdr, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read_datain(&g_dev, token, 0, hdr, 16));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read_datain(&g_dev, token, 0, hdr, 17));
    /* reset 使 token 失效 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_read(&g_dev, token, 0, hdr, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_fs_req_write_payload(&g_dev, token, 0, hdr, 4));
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
