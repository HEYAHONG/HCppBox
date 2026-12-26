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
    /* 正常请求：后端写 5 字节 payload */
    g_mock.sync_error = 0;
    g_mock.sync_payload_len = 5;
    memcpy(g_mock.sync_payload, "hello", 5);
    g_mock.sync_write_payload = 1;
    g_mock.sync_no_reply = 0;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x1234, 40);
    uint64_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 40, 0x10000, 16 + 5);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_before + 1);
    uint32_t used_slot = used_before;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, used_slot) == 21);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 21 && err == 0 && unique == 0x1234);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10000 + 16, "hello", 5) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.opcode == HS_COMMON_VIRTIO_FS_FUSE_GETATTR);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.unique == 0x1234);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.datain_len == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.payload_capacity == 5);
    HS_VIRTIO_TEST_CHECK(g_mock.last_token != 0);
    /* 多描述符流读写：头拆两段，请求带 datain */
    g_mock.sync_payload_len = 0; g_mock.sync_write_payload = 0;
    g_mock.sync_error = 0;
    hs_fs_build_header(&g_env.mem, 0x32000, 0, HS_COMMON_VIRTIO_FS_FUSE_READ, 0x5678, 48);
    memcpy(g_env.mem.buf + 0x32000 + 40, "REQDATA!", 8);
    uint64_t desc = hs_vt_q_base(2, 0);
    uint32_t slot = hs_fs_test_slot_seq[2] % 16u;
    uint32_t d = slot * 2u;
    hs_fs_test_slot_seq[2]++; hs_fs_test_avail_idx[2]++;
    hs_vt_split_desc(&g_env.mem, desc, d, 0x32000, 20, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0x32000 + 20, 28, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0x33000, 16, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, slot, (uint16_t)d, hs_fs_test_avail_idx[2]);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.datain_len == 8);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.in_len == 48);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.writable_len == 16);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
