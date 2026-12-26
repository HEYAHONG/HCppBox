#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 16));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_common_virtio_input_event_t ev;
    /* 空序列/空数组 true；count>0 NULL false */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, NULL, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_input_event_sequence_push(&g_dev, NULL, 1));
    /* 正常逐条收集闭合边界 */
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_common_virtio_input_event_t seq[2] = {{1, 30, 1}, {0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, seq, 2));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_dev.evt_count == 0);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 1 && ev.code == 30 && ev.value == 1);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    /* 未闭合停留；后续 push 闭合边界 */
    hs_input_publish(&g_dev, 0, 2, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 3, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_common_virtio_input_event_t open[1] = {{2, 0, 0xfffffffe}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, open, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 1 && g_dev.seq_open_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2 && g_dev.evt_count == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 2 && g_dev.seq_open_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 4);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 2 && ev.code == 0 && ev.value == 0xfffffffe);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    /* 单事件 SYN 闭合 */
    hs_input_publish(&g_dev, 0, 4, a0, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_common_virtio_input_event_t syn[1] = {{0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, syn, 1));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 5);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* 中途 false 停止：超限整序丢弃后后续元素不处理 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE - 1u; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1,
                (uint16_t)i, i));
    }
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE - 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_open_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE - 1u);
    hs_common_virtio_input_event_t arr[3] = {{1, 100, 1}, {0, 0, 0}, {1, 101, 2}};
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_input_event_sequence_push(&g_dev, arr, 3));
    /* 第一个填满未闭合序列，第二触发整序丢弃，第三不执行 */
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_dev.seq_open_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_calls == 1 &&
            g_mock.last_dropped == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    HS_VIRTIO_TEST_CHECK(g_dev.dropped_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
