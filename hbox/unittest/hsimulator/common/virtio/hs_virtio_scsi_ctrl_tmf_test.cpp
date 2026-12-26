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
static void submit_tmf(uint32_t subtype, uint8_t target, uint64_t id, uint32_t in_len)
{
    hs_scsi_build_tmf(&g_env.mem, 0x30000, subtype, target, id);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 24, 0x10000, in_len);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(setup_queues());
    /* 创建 pending 请求 q2 供取消 */
    g_mock.submit_mode = 1;
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30400, 0, 0x1234, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30400, rlen, 0x10400, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t req_tok = g_mock.pending_token;
    void *req_ctx = g_mock.pending_ctx;
    /* ABORT_TASK: 先完成被取消请求(ABORTED=2)，再写 TMF 响应 */
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK, 0, 0x1234, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    uint32_t sl, resi; uint16_t q; uint8_t st, resp;
    hs_scsi_parse_resp(&g_env.mem, 0x10400, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_ABORTED);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tmf_calls == 1 &&
            g_mock.last_ctrl_view.subtype == HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK);
    /* 旧 token complete 忽略 */
    hs_common_virtio_scsi_req_complete(&g_dev, req_tok, req_ctx, NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    /* QUERY_TASK: 存在 -> FUNCTION_SUCCEEDED(10) */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_make_req(&g_env.mem, 0x30800, 0, 0x2222, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30800, rlen, 0x10800, 108);
    hs_vt_notify(&g_dev.base, 2);
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK, 0, 0x2222, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK, 0, 0x3333, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    /* QUERY_TASK_SET 存在 */
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK_SET, 0, 0, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED);
    /* ABORT_TASK_SET / CLEAR_TASK_SET 取消同 LUN 所有请求 -> ABORTED */
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK_SET, 0, 0, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    hs_scsi_parse_resp(&g_env.mem, 0x10800, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_ABORTED);
    /* I_T_NEXUS_RESET / LOGICAL_UNIT_RESET -> RESET(4) */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_make_req(&g_env.mem, 0x30c00, 1, 0x4444, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30c00, rlen, 0x10c00, 108);
    hs_vt_notify(&g_dev.base, 2);
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET, 1, 0, 1);
    hs_scsi_parse_resp(&g_env.mem, 0x10c00, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_RESET);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_make_req(&g_env.mem, 0x31000, 0, 0x5555, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x31000, rlen, 0x11000, 108);
    hs_vt_notify(&g_dev.base, 2);
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_LOGICAL_UNIT_RESET, 0, 0, 1);
    hs_scsi_parse_resp(&g_env.mem, 0x11000, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_RESET);
    /* CLEAR_ACA 透传/REJECTED 覆盖 */
    g_mock.submit_mode = 0;
    g_mock.tmf_response_set = 1; g_mock.tmf_response = HS_COMMON_VIRTIO_SCSI_S_FUNCTION_REJECTED;
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_CLEAR_ACA, 0, 0, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_FUNCTION_REJECTED);
    g_mock.tmf_response_set = 0;
    /* 非法 subtype -> FUNCTION_REJECTED 不调用后端 */
    uint32_t calls = g_mock.tmf_calls;
    submit_tmf(99, 0, 0, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_FUNCTION_REJECTED);
    HS_VIRTIO_TEST_CHECK(g_mock.tmf_calls == calls);
    /* LUN 格式/存在性错误 */
    hs_scsi_build_tmf(&g_env.mem, 0x30000, HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK, 0, 1);
    g_env.mem.buf[0x30000 + 8] = 0; /* lun[0] != 1 */
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 24, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN);
    g_mock.lun_exists = 0;
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK, 0, 1, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET);
    g_mock.lun_exists = 1;
    /* 异步 TMF token */
    g_mock.tmf_mode = 1; g_mock.pending_token_valid = 0; g_mock.poll_ready = 0;
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK, 0, 0, 1);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0);
    uint32_t used_before = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_common_virtio_scsi_ctrl_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before + 1);
    /* B6：取消非队头 pending 请求，TMF 必须延迟到被取消请求 used 发布之后 */
    g_mock.tmf_mode = 0; g_mock.tmf_response_set = 0;
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    uint32_t rl = hs_scsi_make_req(&g_env.mem, 0x32000, 0, 0x11, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x32000, rl, 0x12000, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t tok_a = g_mock.pending_token;
    void *ctx_a = g_mock.pending_ctx;
    rl = hs_scsi_make_req(&g_env.mem, 0x32400, 0, 0x22, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x32400, rl, 0x12400, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint16_t q2_before = hs_vt_q_used_idx(&g_env.mem, 2);
    uint16_t q0_before = hs_vt_q_used_idx(&g_env.mem, 0);
    uint32_t cancels = g_mock.cancel_calls;
    g_env.mem.buf[0x10000] = 0xAA;
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK, 0, 0x22, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_before);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == q0_before);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == 0xAA);
    hs_common_virtio_scsi_req_complete(&g_dev, tok_a, ctx_a, NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_before);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_before + 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == q0_before + 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    hs_scsi_parse_resp(&g_env.mem, 0x12400, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_ABORTED);
    /* B6：同队列两个 pending 被 TASK_SET 取消 -> 先全部 used 再 TMF used */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    rl = hs_scsi_make_req(&g_env.mem, 0x32800, 0, 0x33, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x32800, rl, 0x12800, 108);
    hs_vt_notify(&g_dev.base, 2);
    rl = hs_scsi_make_req(&g_env.mem, 0x32c00, 0, 0x44, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x32c00, rl, 0x12c00, 108);
    hs_vt_notify(&g_dev.base, 2);
    q2_before = hs_vt_q_used_idx(&g_env.mem, 2);
    q0_before = hs_vt_q_used_idx(&g_env.mem, 0);
    cancels = g_mock.cancel_calls;
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK_SET, 0, 0, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_before + 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == q0_before + 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    hs_scsi_parse_resp(&g_env.mem, 0x12800, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_ABORTED);
    hs_scsi_parse_resp(&g_env.mem, 0x12c00, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_ABORTED);
    /* B6：异步 TMF + 非队头取消同样延迟 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    rl = hs_scsi_make_req(&g_env.mem, 0x33000, 0, 0x55, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x33000, rl, 0x13000, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t tok_c = g_mock.pending_token;
    void *ctx_c = g_mock.pending_ctx;
    rl = hs_scsi_make_req(&g_env.mem, 0x33400, 0, 0x66, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x33400, rl, 0x13400, 108);
    hs_vt_notify(&g_dev.base, 2);
    g_mock.tmf_mode = 1; g_mock.pending_token_valid = 0; g_mock.poll_ready = 0;
    q2_before = hs_vt_q_used_idx(&g_env.mem, 2);
    q0_before = hs_vt_q_used_idx(&g_env.mem, 0);
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK, 0, 0x66, 1);
    uint64_t tmf_tok2 = g_mock.pending_token;
    void *tmf_ctx2 = g_mock.pending_ctx;
    hs_common_virtio_scsi_ctrl_complete(&g_dev, tmf_tok2, tmf_ctx2,
            HS_COMMON_VIRTIO_SCSI_S_OK, 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_before);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == q0_before);
    hs_common_virtio_scsi_req_complete(&g_dev, tok_c, ctx_c, NULL);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_before + 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == q0_before + 1);
    g_mock.tmf_mode = 0;
    /* B6：跨请求队列取消 -> 各请求队列 used 均先于 TMF used */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    rl = hs_scsi_make_req(&g_env.mem, 0x33c00, 0, 0x88, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x33c00, rl, 0x13c00, 108);
    hs_vt_notify(&g_dev.base, 2);
    rl = hs_scsi_make_req(&g_env.mem, 0x34000, 0, 0x99, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 3, 0x34000, rl, 0x14000, 108);
    hs_vt_notify(&g_dev.base, 3);
    uint16_t q2_cross = hs_vt_q_used_idx(&g_env.mem, 2);
    uint16_t q3_cross = hs_vt_q_used_idx(&g_env.mem, 3);
    q0_before = hs_vt_q_used_idx(&g_env.mem, 0);
    cancels = g_mock.cancel_calls;
    submit_tmf(HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK_SET, 0, 0, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_cross + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == q3_cross + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == q0_before + 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    hs_scsi_parse_resp(&g_env.mem, 0x13c00, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_ABORTED);
    hs_scsi_parse_resp(&g_env.mem, 0x14000, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_ABORTED);
    /* B7：I_T_NEXUS_RESET 忽略单级 LUN，按 lun[1] target 处理 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    rl = hs_scsi_make_req(&g_env.mem, 0x33800, 1, 0x77, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x33800, rl, 0x13800, 108);
    hs_vt_notify(&g_dev.base, 2);
    q2_before = hs_vt_q_used_idx(&g_env.mem, 2);
    cancels = g_mock.cancel_calls;
    hs_scsi_build_tmf(&g_env.mem, 0x30000,
            HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET, 1, 0);
    g_env.mem.buf[0x30000 + 8] = 0; /* lun[0]!=1 必须被忽略 */
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 24, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == q2_before + 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    hs_scsi_parse_resp(&g_env.mem, 0x13800, &sl, &resi, &q, &st, &resp);
    HS_VIRTIO_TEST_CHECK(resp == HS_COMMON_VIRTIO_SCSI_S_RESET);
    /* 单级 LUN 字段不存在但 target 存在：查询规范 target LUN 成功 */
    g_mock.lun_exists = 1; g_mock.lun_info_canonical_only = 1;
    uint32_t tmf_calls_before = g_mock.tmf_calls;
    hs_scsi_build_tmf(&g_env.mem, 0x30000,
            HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET, 2, 0);
    g_env.mem.buf[0x30000 + 8] = 0;
    g_env.mem.buf[0x30000 + 10] = 5; /* 单级 LUN 字段不存在/non-zero */
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 24, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == HS_COMMON_VIRTIO_SCSI_S_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tmf_calls == tmf_calls_before + 1);
    uint8_t canonical[8] = {1, 2, 0, 0, 0, 0, 0, 0};
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.issuer_lun, canonical, 8) == 0);
    /* target 不存在 -> BAD_TARGET 不调用后端 */
    g_mock.lun_exists = 0;
    tmf_calls_before = g_mock.tmf_calls;
    hs_scsi_build_tmf(&g_env.mem, 0x30000,
            HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET, 3, 0);
    g_env.mem.buf[0x30000 + 8] = 0;
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 24, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] ==
            HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET);
    HS_VIRTIO_TEST_CHECK(g_mock.tmf_calls == tmf_calls_before);
    g_mock.lun_exists = 1; g_mock.lun_info_canonical_only = 0;
    /* 控制槽 queue_reset 取消 pending token */
    g_mock.tmf_mode = 0;
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
