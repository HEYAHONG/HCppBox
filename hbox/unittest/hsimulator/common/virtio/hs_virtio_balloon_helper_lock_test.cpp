#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;
static uint16_t g_avail;
static uint32_t g_cb_calls;
static uint32_t g_cb_depth_ok;
static uint32_t g_cb_err;
static uint32_t g_cb_seen_calls;
static uint32_t g_cb_seen_stats;

static hs_common_virtio_balloon_backend_result_t custom_report(
        hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_balloon_pages_t *pages,
        bool poison_negotiated, uint32_t poison_val)
{
    (void)dev;
    (void)pages;
    (void)poison_negotiated;
    (void)poison_val;
    g_cb_calls++;
    g_cb_depth_ok = (g_env.lock.depth == 1u) ? 1u : 0u;
    g_cb_seen_calls = g_env.lock.lock_calls;
    g_cb_seen_stats = g_env.lock.unlock_calls;
    hs_common_virtio_error_t err =
            hs_common_virtio_balloon_set_num_pages_locked(&g_dev, 8);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        g_cb_err = (uint32_t)err;
    }
    hs_common_virtio_balloon_request_stats_locked(&g_dev);
    (void)hs_common_virtio_balloon_get_num_pages_locked(&g_dev);
    (void)hs_common_virtio_balloon_get_actual_locked(&g_dev);
    (void)hs_common_virtio_balloon_get_poison_val_locked(&g_dev);
    (void)hs_common_virtio_balloon_get_hint_cmd_id_locked(&g_dev);
    /* 同步阶段 report_complete_locked 必须安全忽略 */
    hs_common_virtio_balloon_report_complete_locked(&g_dev, ctx, token, true);
    return HS_COMMON_VIRTIO_BALLOON_BACKEND_OK;
}

static void publish_q4(uint16_t head)
{
    uint16_t slot = (uint16_t)(g_avail % 4u);
    uint16_t idx = (uint16_t)(g_avail + 1u);
    hs_vt_q_split_publish(&g_env.mem, 4, slot, head, idx);
    g_avail++;
    hs_vt_notify(&g_dev.base, 4);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    uint8_t pval[4] = { 0x44, 0x33, 0x22, 0x11 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, pval, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ,
              HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON }) == HS_COMMON_VIRTIO_OK);
    uint8_t aval[4] = { 0xaa, 0x55, 0, 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 4, aval, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 4, 4) != NULL);
    g_avail = 0;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);

    /* 锁内调用全部 _locked helper：不重入锁、不自动 flush IRQ */
    uint32_t nested = g_env.lock.nested_lock_errors;
    uint32_t irq_calls = g_env.irq.calls;
    uint32_t irq_in_lock = g_env.irq.irq_in_lock;
    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 1);
    uint32_t lock_calls = g_env.lock.lock_calls;
    uint32_t unlock_calls = g_env.lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages_locked(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages_locked(&g_dev) == 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_actual_locked(&g_dev) == 0x55aau);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_poison_val_locked(&g_dev) ==
            0x11223344u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id_locked(&g_dev) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin_locked(&g_dev, 2) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id_locked(&g_dev) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin_locked(&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin_locked(&g_dev, 1) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done_locked(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_done_active == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.free_page_hint_cmd_id ==
            HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_stop_locked(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin_locked(&g_dev, 3) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_stop_locked(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_balloon_request_stats_locked(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == nested);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get_locked(
            &g_dev.base) != 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == irq_calls);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get_locked(
            &g_dev.base) > gen);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlock_calls + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls > irq_calls);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == irq_in_lock);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == nested);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);

    /* 公共包装：各自加锁一次/解锁一次，无嵌套，flush 在锁外 */
    uint32_t g0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t num_before = hs_common_virtio_balloon_get_num_pages(&g_dev);
    HS_VIRTIO_TEST_CHECK(num_before == 5);
    {
        uint32_t lc = g_env.lock.lock_calls;
        uint32_t uc = g_env.lock.unlock_calls;
        uint32_t nc = g_env.lock.nested_lock_errors;
        uint32_t il = g_env.irq.irq_in_lock;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 6) ==
                HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lc + 2);
        HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == uc + 2);
        HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
        HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == nc);
        HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == il);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 6);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
                g0 + 1);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) &
                0x2) != 0);
    }
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_actual(&g_dev) == 0x55aau);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_poison_val(&g_dev) == 0x11223344u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_hint_cmd_id(&g_dev) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 6);

    {
        uint32_t lc = g_env.lock.lock_calls;
        uint32_t uc = g_env.lock.unlock_calls;
        uint32_t nc = g_env.lock.nested_lock_errors;
        uint32_t il = g_env.irq.irq_in_lock;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 4) ==
                HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lc + 2 &&
                g_env.lock.unlock_calls == uc + 2 &&
                g_env.lock.depth == 0 &&
                g_env.lock.nested_lock_errors == nc &&
                g_env.irq.irq_in_lock == il);
        HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth == 1);
        HS_VIRTIO_TEST_CHECK(g_dev.free_page_hint_cmd_id == 4);
        HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
                HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    }
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    {
        uint32_t lc = g_env.lock.lock_calls;
        uint32_t uc = g_env.lock.unlock_calls;
        uint32_t nc = g_env.lock.nested_lock_errors;
        uint32_t il = g_env.irq.irq_in_lock;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
                HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lc + 2 &&
                g_env.lock.unlock_calls == uc + 2 &&
                g_env.lock.depth == 0 &&
                g_env.lock.nested_lock_errors == nc &&
                g_env.irq.irq_in_lock == il);
        HS_VIRTIO_TEST_CHECK(g_dev.hint_done_active == 1);
        HS_VIRTIO_TEST_CHECK(g_dev.free_page_hint_cmd_id ==
                HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE);
    }
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    {
        uint32_t lc = g_env.lock.lock_calls;
        uint32_t uc = g_env.lock.unlock_calls;
        uint32_t nc = g_env.lock.nested_lock_errors;
        uint32_t il = g_env.irq.irq_in_lock;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_stop(&g_dev) ==
                HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lc + 2 &&
                g_env.lock.unlock_calls == uc + 2 &&
                g_env.lock.depth == 0 &&
                g_env.lock.nested_lock_errors == nc &&
                g_env.irq.irq_in_lock == il);
        HS_VIRTIO_TEST_CHECK(g_dev.hint_done_active == 0);
    }
    g_dev.stats_requested = 0;
    {
        uint32_t lc = g_env.lock.lock_calls;
        uint32_t uc = g_env.lock.unlock_calls;
        uint32_t nc = g_env.lock.nested_lock_errors;
        uint32_t il = g_env.irq.irq_in_lock;
        hs_common_virtio_balloon_request_stats(&g_dev);
        HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lc + 2 &&
                g_env.lock.unlock_calls == uc + 2 &&
                g_env.lock.depth == 0 &&
                g_env.lock.nested_lock_errors == nc &&
                g_env.irq.irq_in_lock == il);
        HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    }

    /* report_complete_locked：WAIT 槽校验 ctx/token，旧 token 拒绝，不写 used */
    g_mock.report_result = 2;
    g_mock.report_action = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11000, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 1);
    uint64_t token1 = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *ctx1 = g_mock.last_report_ctx;
    uint32_t gen1 = g_mock.last_report_gen;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 0);
    uint32_t irq_calls0 = g_env.irq.calls;
    uint32_t uc0 = g_env.lock.unlock_calls;
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_balloon_report_complete_locked(&g_dev,
            (hs_common_virtio_balloon_page_ctx_t *)((uintptr_t)ctx1 + 8), token1, true);
    hs_common_virtio_balloon_report_complete_locked(&g_dev, ctx1, token1 + 1, true);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 0);
    /* generation 不匹配时必须拒绝 */
    g_dev.priv_generation++;
    hs_common_virtio_balloon_report_complete_locked(&g_dev, ctx1, token1, true);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 0);
    g_dev.priv_generation--;
    hs_common_virtio_balloon_report_complete_locked(&g_dev, ctx1, token1, false);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.ok == 0);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == uc0 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == irq_calls0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);

    /* 公共 report_complete 锁/flush；旧 token 在新 WAIT 上拒绝 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11100, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 2);
    uint64_t token2 = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *ctx2 = g_mock.last_report_ctx;
    HS_VIRTIO_TEST_CHECK(token2 > token1 && ctx2 == ctx1);
    {
        uint32_t lc = g_env.lock.lock_calls;
        uint32_t uc = g_env.lock.unlock_calls;
        uint32_t nc = g_env.lock.nested_lock_errors;
        uint32_t il = g_env.irq.irq_in_lock;
        hs_common_virtio_balloon_report_complete(&g_dev, ctx1, token1, true);
        HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lc + 2 &&
                g_env.lock.unlock_calls == uc + 2 &&
                g_env.lock.depth == 0 &&
                g_env.lock.nested_lock_errors == nc &&
                g_env.irq.irq_in_lock == il);
    }
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 0);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_balloon_report_complete_locked(&g_dev, ctx2, token1, true);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 0);
    hs_common_virtio_balloon_report_complete_locked(&g_dev, ctx2, token2, true);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 1 && g_dev.report_ctx.ok == 1);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 1) == 0);
    (void)gen1;

    /* 回调内只调用 _locked helper：锁不重入、IRQ 在锁外 flush */
    g_cb_calls = 0;
    g_cb_depth_ok = 0;
    g_cb_err = 0;
    g_cb_seen_calls = 0;
    g_cb_seen_stats = 0;
    g_dev.backend_copy.report_pages = custom_report;
    g_mock.report_result = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11200, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    uint32_t nested2 = g_env.lock.nested_lock_errors;
    uint32_t il2 = g_env.irq.irq_in_lock;
    uint32_t gen2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t lc2 = g_env.lock.lock_calls;
    uint32_t uc2 = g_env.lock.unlock_calls;
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_cb_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_cb_depth_ok == 1);
    HS_VIRTIO_TEST_CHECK(g_cb_err == 0);
    HS_VIRTIO_TEST_CHECK(g_cb_seen_calls == lc2 + 2);
    HS_VIRTIO_TEST_CHECK(g_cb_seen_stats == uc2 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lc2 + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == uc2 + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == nested2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth == 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == il2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen2 + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 2) == 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == g_env.lock.unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_errors == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
