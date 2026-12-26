#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    const uint32_t poison = 0x11223344u;
    uint8_t pval[4] = { 0x44, 0x33, 0x22, 0x11 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, pval, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_poison_val(&g_dev) == poison);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ,
              HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON }) == HS_COMMON_VIRTIO_OK);
    for(uint32_t q = 0; q < 5; q++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, q, 4) != NULL);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    uint8_t actual[4] = { 0x78, 0x56, 0x34, 0x12 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 4, actual, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_actual(&g_dev) == 0x12345678u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 3) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits != 0);

    /* q2 产生 retained；loop 保留不写 used */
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

    /* q4 WAIT 槽 */
    g_mock.report_result = 2;
    g_mock.report_action = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x10400, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 4, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 1);
    uint64_t token = g_mock.last_report_token;
    void *ctx = g_mock.last_report_ctx;
    uint32_t rgen = g_mock.last_report_gen;
    hs_common_virtio_balloon_pages_t pages = g_mock.report_pages;
    uint8_t stale[4] = { 0xaa, 0xbb, 0xcc, 0xdd };

    /* 其他队列 FIFO、stats 请求/标志、挂起缓存 */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0x11);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10100, 0x22);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x10100, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, 0x10500, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 3, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.deflate_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_count == 1);
    hs_common_virtio_balloon_request_stats(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    g_dev.stats_first_done = 1;
    g_dev.stop_seen = 1;
    g_dev.hint_done_active = 1;
    g_dev.pending_num_pages_valid = 1;
    g_dev.pending_num_pages = 9;
    g_dev.pending_hint_op_valid = 1;
    g_dev.pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_BEGIN;
    g_dev.pending_hint_cmd = 7;

    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t priv_gen = g_dev.priv_generation;
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 3);

    /* 复位：cancel/stats_reset/reset 各一次，不调 deinit，不额外递增 generation */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_token == token);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == priv_gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 0 && g_dev.deflate_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_count == 0 && g_dev.free_page_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_first_done == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stop_seen == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_done_active == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.token == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_ctx.active == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_ctx.token == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.num_pages == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.actual == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.poison_val == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_hint_cmd_id == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_id[0] == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op ==
            HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_cmd == 0);
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(g_dev.actual_shadow[i] == 0);
        HS_VIRTIO_TEST_CHECK(g_dev.poison_shadow[i] == 0);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_actual(&g_dev) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_poison_val(&g_dev) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) == 0);
    for(uint32_t off = 0; off < 16; off += 4)
    {
        uint8_t cfg[4];
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off, cfg,
                4, false) == HS_COMMON_VIRTIO_OK);
        for(uint32_t i = 0; i < 4; i++)
        {
            HS_VIRTIO_TEST_CHECK(cfg[i] == 0);
        }
    }
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, rgen, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 3) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_role_get(&g_dev, &g_dev.base, 4) == 0);
    /* 未重协商前 loop 不再工作 */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);

    /* deinit 只调一次 backend deinit，不重复 reset/cancel */
    hs_common_virtio_balloon_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);

    /* 重新 init 成功且状态干净 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.num_pages == 0 && g_dev.actual == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == 0 && g_dev.hint_state == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_first_done == 0 && g_dev.stats_requested == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 0 && g_mock.stats_reset_calls == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    /* legacy 首缓冲标志 reset 复位 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            1u << 1, false, false) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, 1u << HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ);
    hs_common_virtio_queue_t *q = hs_vt_queue_setup_legacy(&g_dev.base, 2, 4, 3, 0, 4096);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    uint8_t litem[10];
    hs_common_virtio_encode_u16(litem, 1, true);
    hs_common_virtio_encode_u64(litem + 2, 0x55, true);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x12000, litem, sizeof(litem));
    hs_vt_split_desc(&g_env.mem, q->desc_addr, 0, 0x12000, 10, 0, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_first_done == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, 0) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_first_done == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
