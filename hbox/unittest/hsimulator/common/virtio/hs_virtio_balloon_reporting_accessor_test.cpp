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

static void fill_poison(uint64_t addr, uint32_t value, uint8_t *out, size_t len)
{
    for(size_t k = 0; k < len; k++)
    {
        out[k] = (uint8_t)((value >> (8u * ((uint32_t)((addr + k) & 3u)))) & 0xffu);
    }
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            (1u << 4) | (1u << 5), false, false) == HS_COMMON_VIRTIO_OK);
    const uint32_t poison = 0x11223344u;
    uint8_t pval[4] = { 0x44, 0x33, 0x22, 0x11 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, pval, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_poison_val(&g_dev) == poison);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_poison_val_locked(&g_dev) == poison);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON,
              HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 4, 4) != NULL);
    g_avail = 0;

    /* out 描述符忽略，仅 writable 段构成 pages */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x13000, 0xdeadbeefu);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x13000, 4,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 1, 0x11000, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 2, 0x12002, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.report_result == 0);
    g_mock.report_result = 2;
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_report_poison_neg == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_report_poison_val == poison);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.poison_negotiated == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.poison_val == poison);
    uint64_t token = g_mock.last_report_token;
    hs_common_virtio_balloon_page_ctx_t *ctx = g_mock.last_report_ctx;
    uint32_t gen = g_mock.last_report_gen;
    hs_common_virtio_balloon_pages_t pages = g_mock.report_pages;
    HS_VIRTIO_TEST_CHECK(pages.count == 2);
    uint64_t gpa = 0;
    size_t glen = 0;
    HS_VIRTIO_TEST_CHECK(pages.get(pages.ctx, token, gen, 0, &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(gpa == 0x11000 && glen == 4);
    HS_VIRTIO_TEST_CHECK(pages.get(pages.ctx, token, gen, 1, &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(gpa == 0x12002 && glen == 4);
    HS_VIRTIO_TEST_CHECK(!pages.get(pages.ctx, token, gen, 2, &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(!pages.get(pages.ctx, token + 1, gen, 0, &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(!pages.get(pages.ctx, token, gen + 1, 0, &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(!pages.get((hs_common_virtio_balloon_page_ctx_t *)((uintptr_t)ctx + 4), token, gen, 0,
            &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(!pages.get(pages.ctx, token, gen, 0, NULL, &glen));
    HS_VIRTIO_TEST_CHECK(!pages.get(pages.ctx, token, gen, 0, &gpa, NULL));

    /* poison 协商后仅接受按 gpa 低2位轮转的 poison_val 字节模式 */
    uint8_t zero[4] = { 0, 0, 0, 0 };
    uint8_t good0[4];
    uint8_t good1[4];
    uint8_t off1[3];
    fill_poison(0x11000, poison, good0, 4);
    fill_poison(0x12002, poison, good1, 4);
    fill_poison(0x11001, poison, off1, 3);
    HS_VIRTIO_TEST_CHECK(good0[0] == 0x44 && good0[1] == 0x33 &&
            good0[2] == 0x22 && good0[3] == 0x11);
    HS_VIRTIO_TEST_CHECK(good1[0] == 0x22 && good1[1] == 0x11 &&
            good1[2] == 0x44 && good1[3] == 0x33);
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 0, 0, zero, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11000) == 0);
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 0, 0, zero, 3));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11000) == 0);
    HS_VIRTIO_TEST_CHECK(pages.write(pages.ctx, token, gen, 0, 0, good0, 4));
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11000 + i) ==
                good0[i]);
    }
    HS_VIRTIO_TEST_CHECK(pages.write(pages.ctx, token, gen, 0, 1, off1, 3));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11001) == 0x33);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11002) == 0x22);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11003) == 0x11);
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 1, 0, good0, 4));
    HS_VIRTIO_TEST_CHECK(pages.write(pages.ctx, token, gen, 1, 0, good1, 4));
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12002 + i) ==
                good1[i]);
    }
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x13000) == 0xdeadbeefu);
    /* 越界/错误参数/空数据 */
    HS_VIRTIO_TEST_CHECK(pages.write(pages.ctx, token, gen, 0, 4, good0, 0));
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 0, 4, good0, 1));
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 0, 3, good0, 2));
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 0, 0, NULL, 4));
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 2, 0, good0, 4));
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token + 1, gen, 0, 0, good0, 4));
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen + 1, 0, 0, good0, 4));
    HS_VIRTIO_TEST_CHECK(!pages.write((hs_common_virtio_balloon_page_ctx_t *)((uintptr_t)ctx + 4), token, gen, 0, 0,
            good0, 4));

    /* 完成即失效 accessor；used0 */
    hs_common_virtio_balloon_report_complete(&g_dev, ctx, token, true);
    HS_VIRTIO_TEST_CHECK(g_dev.report_ctx.done == 1);
    HS_VIRTIO_TEST_CHECK(!pages.write(pages.ctx, token, gen, 0, 0, good0, 4));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);

    /* queue_reset 递增 generation 并使旧 accessor 失效，新链使用新 generation */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x14000, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 2);
    uint64_t old_token = g_mock.last_report_token;
    uint32_t old_gen = g_mock.last_report_gen;
    hs_common_virtio_balloon_pages_t old_pages = g_mock.report_pages;
    uint64_t old_gpa = 0;
    size_t old_len = 0;
    HS_VIRTIO_TEST_CHECK(old_pages.get(old_pages.ctx, old_token, old_gen, 0,
            &old_gpa, &old_len));
    HS_VIRTIO_TEST_CHECK(old_gpa == 0x14000 && old_len == 4);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 4);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls >= 1);
    uint8_t good_old[4];
    fill_poison(0x14000, poison, good_old, 4);
    HS_VIRTIO_TEST_CHECK(!old_pages.write(old_pages.ctx, old_token, old_gen, 0, 0,
            good_old, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x14000) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 4, 4) != NULL);
    g_avail = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q4_DESC, 0, 0x14100, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    publish_q4(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.report_calls == 3);
    uint64_t new_token = g_mock.last_report_token;
    uint32_t new_gen = g_mock.last_report_gen;
    hs_common_virtio_balloon_pages_t new_pages = g_mock.report_pages;
    HS_VIRTIO_TEST_CHECK(new_gen == g_dev.priv_generation && new_gen != old_gen);
    HS_VIRTIO_TEST_CHECK(new_token > old_token);
    uint8_t good_new[4];
    fill_poison(0x14100, poison, good_new, 4);
    HS_VIRTIO_TEST_CHECK(!old_pages.write(old_pages.ctx, old_token, old_gen, 0, 0,
            good_new, 4));
    HS_VIRTIO_TEST_CHECK(new_pages.write(new_pages.ctx, new_token, new_gen, 0, 0,
            good_new, 4));
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x14100 + i) ==
                good_new[i]);
    }
    hs_common_virtio_balloon_report_complete(&g_dev, g_mock.last_report_ctx,
            new_token, true);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 4, 0) == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
