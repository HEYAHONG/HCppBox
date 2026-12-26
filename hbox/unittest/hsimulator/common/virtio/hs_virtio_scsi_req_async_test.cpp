#include "hs_virtio_scsi_test_common.h"

static hs_common_virtio_scsi_t g_dev;
static hs_vt_env_t g_env;
static hs_scsi_test_mock_t g_mock;
static hs_common_virtio_scsi_backend_t g_backend;

static bool setup_default(void)
{
    if(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_scsi_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return true;
}
static bool setup_queues(void)
{
    for(uint32_t q = 0; q < 4; q++)
        if(hs_vt_q_setup_split(&g_dev.base, q, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(setup_queues());
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0xA1, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, rlen, 0x10000, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    uint32_t writes = g_env.mem.write_calls;
    uint32_t isr = hs_common_virtio_device_interrupt_status_get(&g_dev.base);
    (void)isr;
    /* req_complete_locked 只记录 */
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_scsi_cmd_result_t res; memset(&res, 0, sizeof(res));
    res.response = 0; res.status = 2; res.data_in_len = 0;
    hs_common_virtio_scsi_req_complete_locked(&g_dev, token, ctx, &res);
    HS_VIRTIO_TEST_CHECK(g_env.mem.write_calls == writes);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    /* 重复/非法忽略 */
    hs_common_virtio_scsi_req_complete(&g_dev, token, ctx, &res);
    hs_common_virtio_scsi_req_complete(&g_dev, token ^ 1, ctx, &res);
    hs_common_virtio_scsi_req_complete(&g_dev, 0, NULL, &res);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    /* 同队列 FIFO：第二个 sync 在第一个完成后完成 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_make_req(&g_env.mem, 0x30400, 0, 0xA2, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30400, rlen, 0x10400, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token2 = g_mock.pending_token;
    void *ctx2 = g_mock.pending_ctx;
    g_mock.submit_mode = 0; g_mock.result.response = 0; g_mock.result.data_in_len = 0;
    hs_scsi_make_req(&g_env.mem, 0x30800, 0, 0xA3, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30800, rlen, 0x10800, 108);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    /* 完成第一个 -> loop 依次写回 */
    hs_common_virtio_scsi_cmd_result_t r2; memset(&r2, 0, sizeof(r2));
    r2.response = 0; r2.status = 1;
    hs_common_virtio_scsi_req_complete_locked(&g_dev, token2, ctx2, &r2);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 3);
    uint32_t sl, resi; uint16_t q; uint8_t st, resp;
    hs_scsi_parse_resp(&g_env.mem, 0x10000, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == 0 && st == 2);
    hs_scsi_parse_resp(&g_env.mem, 0x10400, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == 0 && st == 1);
    hs_scsi_parse_resp(&g_env.mem, 0x10800, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == 0);
    /* poll 完成路径 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0; g_mock.poll_ready = 1;
    g_mock.poll_result = res; g_mock.poll_result.response = 0;
    g_mock.last_view = g_mock.last_view;
    hs_scsi_make_req(&g_env.mem, 0x30c00, 0, 0xA4, 32, false, 0, 0, 0);
    hs_scsi_submit_req(&g_dev, &g_env, 3, 0x30c00, rlen, 0x10c00, 108);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 1);
    /* cancel 清理 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0; g_mock.poll_ready = 0;
    hs_scsi_make_req(&g_env.mem, 0x31000, 0, 0xA5, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x31000, rlen, 0x11000, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t tok3 = g_mock.pending_token;
    void *ctx3 = g_mock.pending_ctx;
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_token == tok3);
    hs_common_virtio_scsi_req_complete(&g_dev, tok3, ctx3, NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 3);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
