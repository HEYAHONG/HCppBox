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
    hs_common_virtio_input_event_t ev;
    /* MAX_SEQUENCE 未闭合超限整序丢弃+清空+false+events_dropped */
    HS_VIRTIO_TEST_CHECK(init_dev());
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1,
                (uint16_t)i, i));
    }
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_open_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_input_event_push(&g_dev, 1, 99, 99));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_dev.seq_open_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_calls == 1 &&
            g_mock.last_dropped == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    HS_VIRTIO_TEST_CHECK(g_dev.dropped_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE);
    /* 清空后可继续注入 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 1 && g_dev.seq_close[0] == 1);
    hs_common_virtio_input_deinit(&g_dev);

    /* 闭合序列槽满：未闭合序列为空直接 false 不丢弃已有闭合序列 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, (uint32_t)i));
    }
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE &&
            g_dev.seq_open_count == 0);
    uint32_t drop_calls = g_mock.dropped_calls;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_input_event_push(&g_dev, 1, 1, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE &&
            g_dev.seq_open_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_calls == drop_calls && g_dev.dropped_count == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* 序列长度>队列 size_max=16：即使有16 held 槽也整序丢弃不部分写 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    uint8_t sentinel[32]; memset(sentinel, 0xc3, sizeof(sentinel));
    hs_virtio_test_mem_store_bytes(&g_env.mem, a0, sentinel, 32);
    for(uint32_t i = 0; i < 16u; i++)
    {
        hs_input_publish(&g_dev, 0, i, a0, 32, true, 0, 0);
    }
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 16);
    for(uint32_t i = 0; i < 16u; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1,
                (uint16_t)i, i));
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 17);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 16 && g_dev.seq_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_dropped == 17 && g_mock.dropped_total == 17 &&
            g_dev.dropped_count == 17);
    uint8_t got[32]; hs_virtio_test_mem_load_bytes(&g_env.mem, a0, got, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(got, sentinel, 32) == 0);
    /* held 槽保留，较小序列可投递 */
    hs_common_virtio_input_event_t small_seq[2] = {{1, 55, 7}, {0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, small_seq, 2));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 14);
    hs_common_virtio_input_deinit(&g_dev);

    /* 槽/描述符释放后可复用 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a0 + 64u, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    hs_common_virtio_input_event_sequence_push(&g_dev, small_seq, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && hs_input_used_idx(&g_dev, 0) == 2);
    /* 复用已完成描述符0/1再投递 */
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a0 + 64u, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    small_seq[0].code = 56; small_seq[0].value = 8;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, small_seq, 2));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 4);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.code == 56 && ev.value == 8);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
