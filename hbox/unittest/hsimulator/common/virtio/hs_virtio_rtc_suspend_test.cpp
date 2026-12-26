#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;

static bool run(void)
{
    hs_common_virtio_rtc_clock_info_t clocks[1];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 1) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_RTC_F_ALARM }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);

    /* backend suspend=PENDING 透传 */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_PENDING;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));

    /* 活动请求等待完成时 suspend_ready=PENDING，drain 完成请求后挂起 */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    g_mock.read_mode[0] = HS_RTC_MOCK_PENDING;
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x0001u;
    opt.clock_id = 0;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, 0, 1, &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    /* drain 阶段 complete 只记录，随后 loop 写响应/used 并挂起 */
    hs_common_virtio_rtc_complete_read(&g_dev, ctx, token, 4321);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 4321);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));

    /* suspended 期间 alarm 事件仅缓存，恢复后活跃 loop 投递 */
    hs_common_virtio_rtc_notify_alarm(&g_dev, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x11000, 16,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11000) == 0x2000);
    HS_VIRTIO_TEST_CHECK(g_dev.clock_state[0].alarm_event_pending == 0);

    /* suspend 失败路径 */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) != HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
