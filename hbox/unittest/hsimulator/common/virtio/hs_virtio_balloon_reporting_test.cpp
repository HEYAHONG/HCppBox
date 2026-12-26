#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;
static uint16_t g_avail;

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
            1u << 5, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING }) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q4 = hs_vt_q_setup_split(&g_dev.base, 4, 4);
    HS_VIRTIO_TEST_CHECK(q4 != NULL);
    HS_VIRTIO_TEST_CHECK(q4->role == 5 && q4->size_max == 64);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_size() > 0);
    g_avail = 0;

    /* 无可写页段（仅 out）：直接确认 used0/false，不调用后端 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x10000, 4, 0, 0);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10000, 0xee);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10000) == 0xee);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) &
            0x1) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);

    /* 同步 OK：页可写、token/ctx 非0、used0/false */
    g_mock.report_result = 0;
    g_mock.report_action = 1;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11000, 8,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    for(uint32_t i = 0; i < 8; i++)
    {
        hs_virtio_test_mem_store_u8(&g_env.mem, 0x11000 + i, 0);
    }
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_report_token != 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_report_ctx == (void *)&g_dev.report_ctx);
    HS_VIRTIO_TEST_CHECK(g_mock.last_report_gen == g_dev.priv_generation);
    HS_VIRTIO_TEST_CHECK(g_mock.last_report_poison_neg == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.report_access_ok == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.report_pages.count == 1);
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11000 + i) ==
                (uint8_t)(0x40 + i));
    }
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 0);
    uint8_t stale[4] = { 1, 2, 3, 4 };
    HS_VIRTIO_TEST_CHECK(!g_mock.report_pages.write(g_mock.last_report_ctx,
            g_mock.last_report_token, g_mock.last_report_gen, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11000) == 0x40);

    /* 同步 ERROR 仍确认 used0/false，页写访问器仍可用 */
    g_mock.report_result = 1;
    g_mock.report_action = 1;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11100, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.report_access_ok == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11100) == 0x40);
    g_mock.report_result = 0;
    g_mock.report_action = 0;

    /* 多 writable 段链 count=2 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11200, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 1, 0x11204, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_pages.count == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 3) == 0);

    /* FIFO 队头 WAIT 阻塞后续；完成 API 校验 ctx/token；ok=false 也确认 */
    g_mock.report_result = 2;
    g_mock.report_action = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11300, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 1, 0x11304, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 2, 0x11400, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 3, 0x11404, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    publish_q4(2);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.phase == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_fifo[g_dev.reporting_head].state == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 4);
    uint64_t token1 = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *ctx1 = g_mock.last_report_ctx;
    uint32_t gen1 = g_mock.last_report_gen;
    hs_common_virtio_balloon_pages_t pages1 = g_mock.report_pages;
    uint64_t gpa = 0;
    size_t glen = 0;
    HS_VIRTIO_TEST_CHECK(pages1.get(pages1.ctx, token1, gen1, 1, &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(gpa == 0x11304 && glen == 4);
    /* 错误 ctx/token 忽略 */
    hs_common_virtio_balloon_report_complete(&g_dev, (hs_common_virtio_balloon_page_ctx_t *)((uintptr_t)ctx1 + 8),
            token1, true);
    hs_common_virtio_balloon_report_complete(&g_dev, ctx1, token1 + 1, true);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 4);
    hs_common_virtio_balloon_report_complete(&g_dev, ctx1, token1, false);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.ok == 0);
    HS_VIRTIO_TEST_CHECK(!pages1.write(pages1.ctx, token1, gen1, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 5);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 1);
    uint64_t token2 = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *ctx2 = g_mock.last_report_ctx;
    uint32_t gen2 = g_mock.last_report_gen;
    hs_common_virtio_balloon_pages_t pages2 = g_mock.report_pages;
    HS_VIRTIO_TEST_CHECK(token2 != token1 && ctx2 == &g_dev.report_ctx);
    HS_VIRTIO_TEST_CHECK(!pages1.write(pages1.ctx, token1, gen1, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(!pages2.write(pages2.ctx, token2, gen2 + 1, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(!pages2.write(pages2.ctx, token2 + 7, gen2, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(!pages2.write(pages2.ctx, token2, gen2, 2, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(!pages2.write(pages2.ctx, token2, gen2, 0, 0, NULL, 4));
    HS_VIRTIO_TEST_CHECK(!pages2.write(pages2.ctx, token2, gen2, 0, 4, stale, 4));
    HS_VIRTIO_TEST_CHECK(!pages2.get(pages2.ctx, token2, gen2, 2, &gpa, &glen));
    uint8_t data2[4] = { 0xab, 0xcd, 0, 0 };
    HS_VIRTIO_TEST_CHECK(pages2.write(pages2.ctx, token2, gen2, 0, 0, data2, 2));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11400) == 0xab);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11401) == 0xcd);
    g_mock.report_action = 0;
    hs_common_virtio_balloon_report_complete(&g_dev, ctx2, token2, true);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.ok == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 6);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 0);

    /* queue_reset(4) 取消 WAIT token、失效 accessor、不写 used，之后可重建队列 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11500, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 6);
    uint64_t token3 = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *ctx3 = g_mock.last_report_ctx;
    uint32_t gen3 = g_mock.last_report_gen;
    hs_common_virtio_balloon_pages_t pages3 = g_mock.report_pages;
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 1);
    uint32_t gen_before = g_dev.priv_generation;
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 4);
    uint32_t cancels = g_mock.cancel_calls;
    hs_vt_mmio_queue_reset(&g_dev.mmio, 4);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_token == token3);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_ctx == ctx3);
    HS_VIRTIO_TEST_CHECK(g_dev.reporting_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.active == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.priv_generation == gen_before + 1);
    HS_VIRTIO_TEST_CHECK(!pages3.write(pages3.ctx, token3, gen3, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == used_before);
    /* 重建 q4 后继续工作 */
    g_mock.report_result = 0;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 4, 4) != NULL);
    g_avail = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11600, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 7);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);

    /* B2 回归：guest 页写 IO 失败时 accessor 必须返回 false，不报告成功 */
    g_mock.report_action = 1;
    uint32_t ok_before = g_mock.report_access_ok;
    uint32_t fail_before = g_mock.report_access_fail;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11700, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    g_env.mem.fail_write_at_addr = 1;
    g_env.mem.fail_write_addr = 0x11700;
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 8);
    HS_VIRTIO_TEST_CHECK(g_mock.report_access_ok == ok_before);
    HS_VIRTIO_TEST_CHECK(g_mock.report_access_fail == fail_before + 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11700) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 1) == 0);
    g_env.mem.fail_write_at_addr = 0;
    g_env.mem.fail_write_addr = 0;
    g_mock.report_action = 0;

    /* deinit 在途 PENDING WAIT token 时调用 backend cancel */
    g_mock.report_result = 2;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x11800, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 9);
    uint64_t wait_token = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *wait_ctx = g_mock.last_report_ctx;
    uint32_t cancels_before_deinit = g_mock.cancel_calls;
    hs_common_virtio_balloon_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels_before_deinit + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_token == wait_token);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cancel_ctx == wait_ctx);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
