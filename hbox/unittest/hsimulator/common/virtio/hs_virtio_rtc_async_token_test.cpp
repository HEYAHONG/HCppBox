#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;
static uint16_t g_idx;

static void publish_req(uint16_t msg_type, uint16_t clock_id, uint8_t hw_counter,
        uint64_t out_addr, uint64_t in_addr, uint32_t out_len, uint32_t in_len)
{
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = msg_type;
    opt.clock_id = clock_id;
    opt.hw_counter = hw_counter;
    opt.out_addr = out_addr;
    opt.in_addr = in_addr;
    opt.out_len = out_len;
    opt.in_len = in_len;
    hs_rtc_make_req(&g_env.mem, (uint16_t)(g_idx % 4u), (uint16_t)(g_idx + 1u), &opt);
    hs_vt_notify(&g_dev.base, 0);
    g_idx++;
}

static bool run(void)
{
    g_idx = 0;
    hs_common_virtio_rtc_clock_info_t clocks[1];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 0, 0x3);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    /* PENDING READ：queue_notify 不调用后端/不写 guest/used/IRQ */
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 0xaa);
    publish_req(0x0001u, 0, 0, 0x10000, 0x10100, 16, 16);
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == 1);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0xaa);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    /* 旧/错 token/ctx 忽略，locked 完成只记录不写 guest/used/IRQ */
    hs_common_virtio_rtc_complete_read_locked(&g_dev, ctx, token + 1, 123);
    hs_common_virtio_rtc_complete_read_locked(&g_dev, &g_env, token, 123);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_rtc_complete_read_locked(&g_dev, ctx, token, 123456);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0xaa);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 123456);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);

    /* 公共包装锁语义，只记录由 loop 写回 */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x1);
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    publish_req(0x0001u, 0, 0, 0x10000, 0x10200, 16, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    token = g_mock.last_token;
    ctx = g_mock.last_ctx;
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_rtc_complete_read(&g_dev, ctx, token, 999);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10208) == 999);

    /* READ_CROSS PENDING + complete_read_cross_locked */
    g_mock.cross_mode[0] = HS_RTC_MOCK_PENDING;
    publish_req(0x0002u, 0, 0, 0x10000, 0x10300, 16, 24);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    token = g_mock.last_token;
    ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(g_mock.cross_calls == 1);
    hs_common_virtio_rtc_complete_read_cross_locked(&g_dev, ctx, token, 500, 777);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10308) == 500);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10310) == 777);

    /* complete_error：非法 status 归一为 EIO */
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    publish_req(0x0001u, 0, 0, 0x10000, 0x10400, 16, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    token = g_mock.last_token;
    ctx = g_mock.last_ctx;
    hs_common_virtio_rtc_complete_error(&g_dev, ctx, token, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) ==
            HS_COMMON_VIRTIO_RTC_S_EIO);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 8);

    /* 旧 ctx/token 不匹配新请求：复用同槽后旧 token 被拒绝 */
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    publish_req(0x0001u, 0, 0, 0x10000, 0x10500, 16, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t old_token = g_mock.last_token;
    void *old_ctx = g_mock.last_ctx;
    hs_common_virtio_rtc_complete_read_locked(&g_dev, old_ctx, old_token, 111);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    /* 新请求同槽，旧 token complete 忽略 */
    publish_req(0x0001u, 0, 0, 0x10000, 0x10600, 16, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t new_token = g_mock.last_token;
    void *new_ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(new_token != old_token && new_ctx == old_ctx);
    hs_common_virtio_rtc_complete_read_locked(&g_dev, old_ctx, old_token, 222);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    hs_common_virtio_rtc_complete_read_locked(&g_dev, new_ctx, new_token, 333);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 6);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10608) == 333);

    /* 队头阻塞：active 请求未完成时不 pop 后续请求 */
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    publish_req(0x0001u, 0, 0, 0x10000, 0x10700, 16, 16);
    publish_req(0x0001u, 0, 0, 0x10000, 0x10800, 16, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == 6);
    token = g_mock.last_token;
    ctx = g_mock.last_ctx;
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_rtc_complete_read_locked(&g_dev, ctx, token, 444);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 7);
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == 7);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10808) == 444);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
