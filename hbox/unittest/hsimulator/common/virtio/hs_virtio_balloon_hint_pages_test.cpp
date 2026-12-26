#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;
static uint16_t g_idx;

static void publish_page_cmd(uint32_t cmd, uint64_t out_addr, uint64_t page_addr,
        uint32_t page_len, bool with_out, bool only_in)
{
    uint16_t slot = (uint16_t)(g_idx % 4u);
    uint16_t new_idx = (uint16_t)(g_idx + 1u);
    if(only_in)
    {
        hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, page_addr, page_len,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    else
    {
        if(with_out)
        {
            hs_common_virtio_encode_u32((uint8_t *)&cmd, cmd, false);
            hs_virtio_test_mem_store_u32(&g_env.mem, out_addr, cmd);
            hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, out_addr,
                    cmd == 0xffffu ? 2u : 4u, HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
            hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 1, page_addr, page_len,
                    HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
        }
        else
        {
            hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, out_addr, 2,
                    HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
            hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 1, page_addr, page_len,
                    HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
        }
    }
    hs_vt_q_split_publish(&g_env.mem, 3, slot, 0, new_idx);
    hs_vt_notify(&g_dev.base, 3);
    g_idx++;
}

static bool run(void)
{
    g_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 3, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 3, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_OK);

    /* 匹配 cmd 进入 ACTIVE，后端收到 token/ctx/cmd/gpa/len，可用 accessor 写页 */
    g_mock.hint_result = 3;
    publish_page_cmd(2, 0x10000, 0x11000, 8, true, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_hint_cmd == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_hint_token != 0 && g_mock.last_hint_ctx != NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.last_hint_gen == g_dev.priv_generation);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_access_ok == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE);
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11000 + i) ==
                (uint8_t)(0x40 + i));
    }
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 3, 0) == 0);
    /* 回调返回后 accessor 失效 */
    uint8_t stale[4] = { 9, 9, 9, 9 };
    HS_VIRTIO_TEST_CHECK(!g_mock.hint_pages.write(g_mock.last_hint_ctx,
            g_mock.last_hint_token, g_mock.last_hint_gen, 0, 0, stale, 4));
    uint64_t gpa = 0;
    size_t glen = 0;
    HS_VIRTIO_TEST_CHECK(!g_mock.hint_pages.get(g_mock.last_hint_ctx,
            g_mock.last_hint_token, g_mock.last_hint_gen, 0, &gpa, &glen));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11000) == 0x40);

    /* 重复当前 ID / 不匹配 ID 忽略页 */
    g_mock.hint_result = 0;
    publish_page_cmd(2, 0x10000, 0x11100, 8, true, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11100) == 0);
    publish_page_cmd(3, 0x10000, 0x11200, 8, true, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11200) == 0);
    /* 无 out（只有 in 页）：ACTIVE 时按当前 cmd 处理 */
    g_mock.hint_result = 3;
    publish_page_cmd(2, 0, 0x11300, 8, false, true);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11300) == 0x40);
    /* out 1..3 字节非法忽略 */
    g_mock.hint_result = 0;
    publish_page_cmd(0xffffu, 0x10000, 0x11400, 8, true, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11400) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE);

    /* 旧 accessor ctx+旧 token/gen 在新请求复用同槽时失败 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 4) ==
            HS_COMMON_VIRTIO_OK);
    uint64_t old_token = g_mock.last_hint_token;
    uint32_t old_gen = g_mock.last_hint_gen;
    hs_common_virtio_balloon_page_ctx_t *old_ctx = g_mock.last_hint_ctx;
    hs_common_virtio_balloon_pages_t old_pages = g_mock.hint_pages;
    g_mock.hint_result = 3;
    publish_page_cmd(4, 0x10000, 0x11500, 8, true, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 3);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11500) == 0x40);
    HS_VIRTIO_TEST_CHECK(!old_pages.write(old_ctx, old_token, old_gen, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(!old_pages.write((hs_common_virtio_balloon_page_ctx_t *)((uintptr_t)old_ctx + 4),
            old_token, old_gen, 0, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11500) == 0x40);

    /* B2 回归：hint 页 guest 写 IO 失败时 accessor 返回 false */
    g_mock.hint_result = 3;
    uint32_t hint_ok_before = g_mock.hint_access_ok;
    uint32_t hint_fail_before = g_mock.hint_access_fail;
    g_env.mem.fail_write_at_addr = 1;
    g_env.mem.fail_write_addr = 0x11580;
    /* 当前 cmd 的 out 重复链会被忽略，改用 only-in 页进入 ACTIVE 页处理 */
    publish_page_cmd(4, 0, 0x11580, 8, false, true);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 4);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_access_ok == hint_ok_before);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_access_fail == hint_fail_before + 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11580) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 3, (g_idx - 1u) % 4u) == 0);
    g_env.mem.fail_write_at_addr = 0;
    g_env.mem.fail_write_addr = 0;
    g_mock.hint_result = 0;

    /* 后端 ERROR 自动设 STOP 并通知配置变化 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    uint32_t gen_before = hs_common_virtio_device_config_generation_get(&g_dev.base);
    g_mock.hint_result = 1;
    publish_page_cmd(5, 0x10000, 0x11600, 8, true, false);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.hint_calls == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, b, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen_before + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 3, (g_idx - 1u) % 4u) == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
