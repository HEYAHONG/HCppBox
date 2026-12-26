#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;
static uint16_t g_idx, g_q1;

static bool send_req(uint16_t msg_type, uint16_t clock_id, uint8_t flags,
        uint64_t alarm_time, uint64_t in_addr, uint32_t in_len)
{
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = msg_type;
    opt.clock_id = clock_id;
    opt.flags = flags;
    opt.alarm_time = alarm_time;
    opt.out_addr = 0x10000;
    opt.in_addr = in_addr;
    opt.out_len = msg_type == 0x1004u ? 24 : 16;
    opt.in_len = in_len;
    hs_rtc_make_req(&g_env.mem, (uint16_t)(g_idx % 4u), (uint16_t)(g_idx + 1u), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_idx++;
    return hs_virtio_test_mem_load_u8(&g_env.mem, in_addr) == 0;
}

static void publish_alarm_buf(uint32_t in_len, uint64_t in_addr)
{
    uint16_t slot = (uint16_t)(g_q1 % 4u);
    uint16_t new_idx = (uint16_t)(g_q1 + 1u);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, in_addr, in_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, slot, 0, new_idx);
    hs_vt_notify(&g_dev.base, 1);
    g_q1++;
}

static bool run(void)
{
    g_idx = 0;
    g_q1 = 0;
    hs_common_virtio_rtc_clock_info_t clocks[2];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_TAI, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    g_mock.snapshot_val[0] = 0;

    /* 启用 alarm time=100，未过期 */
    HS_VIRTIO_TEST_CHECK(send_req(0x1004u, 0, 1, 100, 0x10100, 8));
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);

    /* 推进跨过 alarm，无缓冲 -> pending 保持 */
    g_mock.snapshot_val[0] = 101;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);

    /* 缓冲不足 16：used0 has_write=false 不消费事件 */
    publish_alarm_buf(8, 0x11000);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);

    /* 足够 16 字节 -> 写 notif，消费事件 */
    publish_alarm_buf(16, 0x11100);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 1) == 16);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11100) == 0x2000);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11108) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].last_notified_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].last_notified_time == 100);

    /* 事件注入：仅 latch，由 loop 服务；不支持时钟忽略 */
    hs_common_virtio_rtc_notify_alarm(&g_dev, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[1].alarm_event_pending == 0);
    hs_common_virtio_rtc_notify_alarm(&g_dev, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);
    publish_alarm_buf(16, 0x11200);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11200) == 0x2000);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);

    /* 时钟后退停止事件服务 */
    g_mock.snapshot_val[0] = 150;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* armed_above 仍为1，now>=time 不重复触发 */
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);
    g_mock.snapshot_val[0] = 50;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_armed_above == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);
    /* 再次越过触发 */
    g_mock.snapshot_val[0] = 120;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 3);
    publish_alarm_buf(16, 0x11300);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 4);

    /* 禁用 alarm 清 pending */
    HS_VIRTIO_TEST_CHECK(send_req(0x1005u, 0, 0, 0, 0x10100, 8));
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
