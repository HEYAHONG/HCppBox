#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    hs_common_virtio_input_event_t ev;
    /* 活跃态 loop pop/peek/commit 补充 held 槽并投递；complete 顺序与 notified/IRQ */
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    const uint64_t a2 = HS_INPUT_TEST_EVENTQ_ADDR + 256u;
    const uint64_t a3 = HS_INPUT_TEST_EVENTQ_ADDR + 384u;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_common_virtio_input_event_t seq[2] = {{1, 30, 1}, {0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, seq, 2));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0);
    /* used ring 顺序 id 0,1（complete 顺序 FIFO） */
    uint64_t used_base = hs_vt_q_base(0, 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, used_base + 4u) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, used_base + 12u) == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 8);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 1u) != 0);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.code == 30 && ev.value == 1);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.value == 0);
    /* 再 loop 顺序/IRQ 再次通知 */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_input_publish(&g_dev, 0, 2, a2, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 3, a3, 32, true, 0, 0);
    seq[0].code = 31; seq[0].value = 2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, seq, 2));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 4);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 1u) != 0);
    hs_input_load_event(&g_env.mem, a2, &ev);
    HS_VIRTIO_TEST_CHECK(ev.code == 31 && ev.value == 2);
    hs_common_virtio_input_deinit(&g_dev);

    /* suspend_pending loop 权限：queue_pop/peek/config_bump/changed ERR_STATE；不 pop/投递新序列 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint8_t sentinel[32]; memset(sentinel, 0x7d, sizeof(sentinel));
    hs_virtio_test_mem_store_bytes(&g_env.mem, a0, sentinel, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, a1, sentinel, 32);
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    hs_input_publish(&g_dev, 0, 2, a2, 32, true, 0, 0); /* 仅 avail 未 notify */
    HS_VIRTIO_TEST_CHECK(g_dev.ops.suspend_ready(&g_dev, &g_dev.base, true) ==
            HS_COMMON_VIRTIO_SUSPEND_PENDING);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            (uint8_t)(status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q0 = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q0, &chain) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_queue_cursor_t cursor;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q0, &cursor) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump_locked(&g_dev.base) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed_locked(&g_dev.base, true) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    uint32_t used_before = hs_input_used_idx(&g_dev, 0);
    hs_common_virtio_device_queue_notify_locked(&g_dev.base, 0); /* core 门控不调用 */
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK); /* drain */
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == used_before + 2u);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.active_false_count == 1);
    uint8_t got[32]; hs_virtio_test_mem_load_bytes(&g_env.mem, a0, got, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(got, sentinel, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    /* suspended loop 不被 core 调用：avail 链不 pop */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    hs_input_publish(&g_dev, 0, 3, a3, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    /* resume_pending 期间 core 不调设备 loop，之后 active loop 补充 held 槽 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2); /* desc2/desc3 补充 */
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == used_before + 2u);
    /* resetting 时 core loop 不调用设备 loop */
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t pre_evt = g_dev.evt_count;
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_begin_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resetting(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == pre_evt);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
