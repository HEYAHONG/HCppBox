#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static void reset_queue_no_loop(uint32_t index)
{
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, index);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
}

static bool run(void)
{
    /* 不可用队列 index 返回 ERR_QUEUE */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0u, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 5) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 2) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 3) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 4) == HS_COMMON_VIRTIO_ERR_QUEUE);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 1) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_balloon_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ,
              HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON }) == HS_COMMON_VIRTIO_OK);
    for(uint32_t q = 0; q < 5; q++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, q, 4) != NULL);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 7) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);

    /* q0/q1：各自清理且不影响对方，不写 used/IRQ */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0x11);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10100, 0x22);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x10100, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.deflate_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == 0);
    reset_queue_no_loop(0);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.deflate_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    reset_queue_no_loop(1);
    HS_VIRTIO_TEST_CHECK(g_dev.deflate_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 0);

    /* q3：清 FIFO、保留协议配置/banned/状态、递增 generation */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 3) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_hint_cmd_id == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits != 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, 0x10300, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 3, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_count == 1);
    reset_queue_no_loop(3);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_hint_cmd_id == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    /* q2：retained/FIFO/request 清理，保留 first_done，不写 used/IRQ */
    uint8_t item[10];
    hs_common_virtio_encode_u16(item, 1, false);
    hs_common_virtio_encode_u64(item + 2, 0x1234, false);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10200, item, sizeof(item));
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, 0x10200, 10, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 1);
    g_dev.stats_first_done = 1;
    hs_common_virtio_balloon_request_stats(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    uint32_t gen_before_q2 = g_dev.priv_generation;
    reset_queue_no_loop(2);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_first_done == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == gen_before_q2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_reset_calls == 0);

    /* q4：取消 WAIT token、清槽/ctx、递增 generation */
    g_mock.report_result = 2;
    g_mock.report_action = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x10400, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 4, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 1);
    uint64_t token = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *ctx = g_mock.last_report_ctx;
    uint32_t gen_before_q4 = g_dev.priv_generation;
    reset_queue_no_loop(4);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_token == token);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == gen_before_q4 + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    /* 配置与其他队列状态保留 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 7);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen + 1);

    /* 挂起期间公共 hint_stop 缓存 pending 事件；q3 queue_reset 清该缓存 */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    uint32_t gen_cfg = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_stop(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op ==
            HS_COMMON_VIRTIO_BALLOON_PENDING_OP_STOP);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen_cfg);
    /* 挂起态 mmio 不允许 queue_reset；直接调用 ops 回调验证辅助缓存清理 */
    reset_queue_no_loop(3);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 1);
    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 3) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op ==
            HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_cmd == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen_cfg);
    /* 恢复后 pending 已清，不应用 STOP */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen_cfg);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation >= 3);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
