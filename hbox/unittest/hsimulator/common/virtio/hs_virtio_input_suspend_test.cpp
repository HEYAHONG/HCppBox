#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_input_cfg_entry_t g_entry;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool init_dev(void)
{
    hs_input_cfg_entry_init(&g_entry, HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 3);
    memcpy(g_entry.data, "abc", 3);
    hs_input_test_prepare(&g_mock, &g_backend, &g_entry, 1);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND}) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 8));
    return true;
}
static bool read_event(uint64_t addr, hs_common_virtio_input_event_t *ev)
{
    hs_input_load_event(&g_env.mem, addr, ev);
    return true;
}
static bool run(void)
{
    hs_common_virtio_input_event_t ev;
    HS_VIRTIO_TEST_CHECK(init_dev());
    /* 设置 select 视图供挂起缓存测试验证不改配置 */
    uint8_t sel[2] = {HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, sel, 2,
            false) == HS_COMMON_VIRTIO_OK);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME);
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    const uint64_t a2 = HS_INPUT_TEST_EVENTQ_ADDR + 256u;
    const uint64_t a3 = HS_INPUT_TEST_EVENTQ_ADDR + 384u;
    const uint64_t a4 = HS_INPUT_TEST_EVENTQ_ADDR + 512u;
    const uint64_t a5 = HS_INPUT_TEST_EVENTQ_ADDR + 640u;
    uint8_t sentinel[32]; memset(sentinel, 0x9b, sizeof(sentinel));
    hs_virtio_test_mem_store_bytes(&g_env.mem, a0, sentinel, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, a1, sentinel, 32);
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    hs_common_virtio_input_event_t s1[2] = {{1, 30, 1}, {0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, s1, 2));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.suspend_ready(&g_dev, &g_dev.base, true) ==
            HS_COMMON_VIRTIO_SUSPEND_PENDING);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            (uint8_t)(status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    /* 挂起期间发布4个新槽（不 notify）供恢复后投递 */
    for(uint32_t i = 2; i < 6u; i++)
    {
        uint64_t addr = i < 2u ? a0 : (i == 2u ? a2 : (i == 3u ? a3 : (i == 4u ? a4 : a5)));
        hs_input_publish(&g_dev, 0, i, addr, 32, true, 0, 0);
    }
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK); /* drain */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 2); /* 闭合序列保留 */
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2 &&
            hs_input_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.active_false_count == 1);
    uint8_t got[32]; hs_virtio_test_mem_load_bytes(&g_env.mem, a0, got, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(got, sentinel, 32) == 0);
    /* 挂起期间 event_push 缓存、不投递、不改配置/不 bump */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    /* resume_pending 期间事件缓存不投递 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 4);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK); /* resume clear */
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK); /* active deliver */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 6);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.active_true_count == 2 && g_mock.last_active);
    HS_VIRTIO_TEST_CHECK(read_event(a2, &ev) && ev.code == 30 && ev.value == 1);
    HS_VIRTIO_TEST_CHECK(read_event(a3, &ev) && ev.type == 0 && ev.value == 0);
    HS_VIRTIO_TEST_CHECK(read_event(a4, &ev) && ev.type == 0 && ev.value == 0);
    HS_VIRTIO_TEST_CHECK(read_event(a5, &ev) && ev.type == 0 && ev.value == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* 挂起期间缓存满整序丢弃 + events_dropped */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            (uint8_t)(status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1,
                (uint16_t)i, i));
    }
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_input_event_push(&g_dev, 1, 99, 99));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_dev.seq_open_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_calls == 1 &&
            g_mock.last_dropped == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    HS_VIRTIO_TEST_CHECK(g_dev.dropped_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 1 && g_dev.seq_close[0] == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    hs_common_virtio_input_deinit(&g_dev);

    /* suspend FAILED 直接返回 + core 顺序 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_dev.suspend_failed = 1;
    HS_VIRTIO_TEST_CHECK(g_dev.ops.suspend_ready(&g_dev, &g_dev.base, true) ==
            HS_COMMON_VIRTIO_SUSPEND_FAILED);
    uint32_t g1 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            (uint8_t)(status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending(&g_dev.base));
    uint8_t st = hs_common_virtio_device_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == g1 + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* resume FAILED core 顺序 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            (uint8_t)(status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    g_dev.suspend_failed = 1;
    uint32_t g2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending(&g_dev.base));
    uint8_t st2 = hs_common_virtio_device_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK((st2 & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((st2 & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((st2 & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == g2);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
