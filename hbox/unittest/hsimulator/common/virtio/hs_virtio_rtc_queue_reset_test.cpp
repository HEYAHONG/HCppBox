#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;

static void make_req(uint16_t slot, uint16_t new_idx, uint16_t msg_type,
        uint16_t clock_id, uint8_t flags, uint64_t alarm_time,
        uint64_t out_addr, uint64_t in_addr, uint32_t in_len)
{
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = msg_type;
    opt.clock_id = clock_id;
    opt.flags = flags;
    opt.alarm_time = alarm_time;
    opt.out_addr = out_addr;
    opt.in_addr = in_addr;
    opt.out_len = msg_type == 0x1004u ? 24 : 16;
    opt.in_len = in_len;
    hs_rtc_make_req(&g_env.mem, slot, new_idx, &opt);
}

static bool run(void)
{
    hs_common_virtio_rtc_clock_info_t clocks[1];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);

    /* 设置 alarm 状态 */
    make_req(0, 1, 0x1004u, 0, 1, 500, 0x10000, 0x10100, 8);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);

    /* requestq 活动 PENDING，queue_reset(0) 取消并清工作/ctx/token，保留 alarm 状态 */
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    make_req(1, 2, 0x0001u, 0, 0, 0, 0x10000, 0x10200, 16);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.request_work_pending == 1);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.request_work_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.req_ctx[0].token == 0);
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 0);
    /* 旧 complete 忽略 */
    hs_common_virtio_rtc_complete_read(&g_dev, ctx, token, 123);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before);
    /* alarm 状态保留 */
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    make_req(0, 1, 0x1003u, 0, 0, 0, 0x10000, 0x10300, 24);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10308) == 500);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10310) == 1);

    /* alarmq 事件 pending，queue_reset(1) 清事件与工作标志，保留时间/使能 */
    hs_common_virtio_rtc_notify_alarm(&g_dev, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);
    g_dev.alarm_work_pending = 1;
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.alarm_work_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_time == 500);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_enabled == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    /* 队列复位后重新收发正常 */
    g_mock.read_mode[0] = HS_RTC_MOCK_OK;
    g_mock.read_val[0] = 888;
    make_req(1, 2, 0x0001u, 0, 0, 0, 0x10000, 0x10400, 16);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10408) == 888);
    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset((void *)&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_QUEUE);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
