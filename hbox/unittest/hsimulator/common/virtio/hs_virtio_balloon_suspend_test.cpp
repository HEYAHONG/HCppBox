#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static bool run(void)
{
    const uint32_t caps = (1u << 1) | (1u << 3) | (1u << 5);
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            caps, false, false) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ,
              HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING }) == HS_COMMON_VIRTIO_OK);
    for(uint32_t q = 0; q < 5; q++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, q, 4) != NULL);
    }

    /* 空闲时 backend suspend READY/PENDING 透传 */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(g_mock.suspend_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_suspend_flag == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(g_mock.suspend_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_suspend_flag == 0);

    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_PENDING;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));

    /* 配置与队列准备 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 4) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 3) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    uint8_t item[10];
    hs_common_virtio_encode_u16(item, 2, false);
    hs_common_virtio_encode_u64(item + 2, 0x44, false);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10200, item, sizeof(item));
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, 0x10200, 10, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tag_calls == 1);

    /* q4 reporting PENDING WAIT */
    g_mock.report_result = 2;
    g_mock.report_action = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x10400, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 4, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 1);
    uint64_t rtoken = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *rctx = g_mock.last_report_ctx;
    uint32_t rgen = g_mock.last_report_gen;

    /* 其余队列排队但不 loop */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0x11);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10100, 0x22);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x10100, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 1);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10300, item, sizeof(item));
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, 0x10300, 10, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, 0x10500, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 3, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.deflate_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 1);

    /* suspend_pending drain：完成非 WAIT 槽、不调用消费性后端、不写配置 */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t inflates = g_mock.inflate_calls;
    uint32_t deflates = g_mock.deflate_calls;
    uint32_t begins = g_mock.stats_begin_calls;
    uint32_t tags = g_mock.stats_tag_calls;
    uint32_t commits = g_mock.stats_commit_calls;
    uint32_t polls = g_mock.stats_poll_calls;
    uint32_t hints = g_mock.hint_calls;
    uint32_t reports = g_mock.report_calls;
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 3, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 0 && g_dev.deflate_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_count == 0 && g_dev.free_page_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 1 && g_dev.report_ctx.done == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == inflates);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == deflates);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == begins);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tag_calls == tags);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_commit_calls == commits);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == hints);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == reports);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen);

    /* suspend_pending 期间 report_complete 仅记录，下一次 loop 写 used 后挂起 */
    hs_common_virtio_balloon_report_complete(&g_dev, rctx, rtoken, false);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.ok == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 0);
    uint32_t s_calls = g_mock.suspend_calls;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == reports);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(g_mock.suspend_calls == s_calls + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_suspend_flag == 1);
    uint8_t stale[4] = { 1, 2, 3, 4 };
    HS_VIRTIO_TEST_CHECK(!g_mock.report_pages.write(g_mock.report_pages.ctx, rtoken,
            rgen, 0, 0, stale, 4));

    /* 挂起期间公共配置更新缓存，不改变可见配置/generation/IRQ */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 9) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_balloon_request_stats(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages == 9);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op ==
            HS_COMMON_VIRTIO_BALLOON_PENDING_OP_DONE);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_poll_calls == polls);

    /* 恢复：loop1 透传 backend suspend(false) 并完成恢复；loop2 活跃应用缓存 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    s_calls = g_mock.suspend_calls;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(g_mock.suspend_calls == s_calls + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_suspend_flag == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 9);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) ==
            HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_done_active == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) &
            0x2) != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_poll_calls == polls);

    /* 恢复后 stats/收发/报页/hint 正常 */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    hs_common_virtio_encode_u16(item, 3, false);
    hs_common_virtio_encode_u64(item + 2, 0x66, false);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10200, item, sizeof(item));
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, 0x10200, 10, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, 2, 0, 3);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == begins + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tag_calls == tags + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 2) == 0);

    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0x33);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == inflates + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[0] == 0x33);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10100, 0x44);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x10100, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == deflates + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[0] == 0x44);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);

    g_mock.report_result = 0;
    g_mock.report_action = 1;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x10600, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 4, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == reports + 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10600) == 0x40);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 2);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    g_mock.hint_result = 0;
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10700, 5);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, 0x10700, 4,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 1, 0x10800, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 3, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == hints + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_hint_cmd == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 2);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* suspend FAILED 路径：ERR_STATE + DEVICE_NEEDS_RESET */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0u, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK(g_mock.suspend_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_suspend_flag == 1);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* resume FAILED 路径 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0u, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK(g_mock.suspend_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_suspend_flag == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
