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
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 3, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    /* 同队列 FIFO：第一个 pending，第二个同步完成但延后到第一个完成之后 */
    g_mock.submit_mode = 1;
    g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0xA1, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x30000, 40, 0x10000, 16);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token_a = g_mock.pending_token;
    void *ctx_a = g_mock.pending_ctx;
    uint32_t used0 = hs_vt_q_used_idx(&g_env.mem, 2);
    g_mock.submit_mode = 0; g_mock.sync_error = 0; g_mock.sync_write_payload = 0;
    g_mock.sync_payload_len = 0;
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0xA2, 40);
    hs_fs_publish_next(&g_env.mem, 2, 0x30400, 40, 0x10400, 16);
    hs_vt_notify(&g_dev.base, 2);
    /* 第二个 sync 不越序完成 */
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used0);
    /* complete_locked 只记录，不写 guest/used/IRQ */
    uint32_t writes = g_env.mem.write_calls;
    uint32_t isr = hs_common_virtio_device_interrupt_status_get(&g_dev.base);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_fs_req_complete_locked(&g_dev, token_a, ctx_a, 0, 0, false);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.mem.write_calls == writes);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == isr);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used0 + 2);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(unique == 0xA1);
    hs_fs_parse_out(&g_env.mem, 0x10400, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(unique == 0xA2);
    /* poll 调后端完成 */
    g_mock.submit_mode = 1;
    g_mock.pending_token_valid = 0;
    g_mock.poll_ready = 1;
    g_mock.pending_error = 0;
    g_mock.pending_payload_len = 0;
    g_mock.pending_no_reply = 0;
    hs_fs_build_header(&g_env.mem, 0x30800, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0xA3, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30800, 40, 0x10800, 16);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 0);
    hs_vt_loop(&g_dev.base);
    hs_fs_parse_out(&g_env.mem, 0x10800, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(unique == 0xA3);
    /* 重复/非法/旧 token+ctx 忽略 */
    uint32_t u = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_common_virtio_fs_req_complete(&g_dev, token_a, ctx_a, 0, 0, false);
    hs_common_virtio_fs_req_complete(&g_dev, 0, NULL, 0, 0, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == u);
    /* 槽满背压后活跃 loop 继续 pop */
    g_mock.submit_mode = 3;
    g_mock.poll_ready = 1; g_mock.pending_token_valid = 0;
    g_mock.pending_count = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_REQ_SLOTS; i++)
    {
        uint64_t oa = 0x10000u + i * 0x100u;
        uint64_t ia = 0x20000u + i * 0x100u;
        hs_fs_build_header(&g_env.mem, oa, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0xB00 + i, 40);
        hs_fs_publish_next(&g_env.mem, 3, oa, 40, ia, 16);
        hs_vt_notify(&g_dev.base, 3);
    }
    HS_VIRTIO_TEST_CHECK(g_mock.pending_count == HS_COMMON_VIRTIO_FS_REQ_SLOTS);
    /* 额外一条 avail：槽满背压不 pop */
    hs_fs_build_header(&g_env.mem, 0x1f000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0xBFF, 40);
    hs_fs_publish_next(&g_env.mem, 3, 0x1f000, 40, 0x2f000, 16);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 20); /* setup 4 + 16 */
    /* poll 完成全部 pending，后续 loop 继续 pop 背压链 */
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.unique == 0xBFF);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 17);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
