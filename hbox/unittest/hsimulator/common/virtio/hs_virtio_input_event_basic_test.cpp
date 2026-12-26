#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    /* 未 DRIVER_OK/FEATURES_OK 非挂起 event_push 返回 false */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_input_event_push(&g_dev, 1, 30, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_mock.active_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(g_mock.active_calls == 0); /* active 惰性检测 */
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    const uint64_t a2 = HS_INPUT_TEST_EVENTQ_ADDR + 256u;
    const uint64_t a3 = HS_INPUT_TEST_EVENTQ_ADDR + 384u;
    /* queue_notify active 回调检测一次；闭合序列事件+SYN_REPORT 需2槽 */
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a0 + 64u, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.active_calls == 1 && g_mock.last_active &&
            g_mock.active_true_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.active_calls == 1); /* 无变化不重复回调 */
    /* 未闭合序列不投递 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0x0001u, 30u, 1u));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2 && g_dev.seq_count == 1);
    /* 闭合后整序投递 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 8);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0);
    hs_common_virtio_input_event_t ev;
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 1 && ev.code == 30 && ev.value == 1);
    hs_input_load_event(&g_env.mem, a0 + 64u, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    /* 多事件内容/顺序：held 槽预取后整序批量投递 */
    hs_input_publish(&g_dev, 0, 2, a1, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 3, a2, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 4, a3, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 3);
    hs_common_virtio_input_event_t seq[3] = {{2, 0, 0xfffffffd}, {1, 1, 1}, {0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, seq, 3));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 2 && ev.code == 0 && ev.value == 0xfffffffd);
    hs_input_load_event(&g_env.mem, a2, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 1 && ev.code == 1 && ev.value == 1);
    hs_input_load_event(&g_env.mem, a3, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    /* 设备 reset active(false) 回调；重新协商后 loop 惰性 active(true) 并可投递 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.active_false_count == 1 && !g_mock.last_active);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(0,1)+2, 0);
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    /* 不 notify：active loop pop 补充 held 槽 */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.active_true_count == 2 && g_mock.last_active);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 8);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
